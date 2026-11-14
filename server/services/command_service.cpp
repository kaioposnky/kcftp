#include "server/services/command_service.hpp"

#include <algorithm>
#include <chrono>  //truncar arquivo existente com FileRepository::create e controlar o tempo de espera
#include <exception>
#include <iostream>
#include <vector>

#include "common/infra/file/file_repository.hpp"
#include "common/infra/transfer_progress.hpp"
#include "common/infra/timeout/timeout_service.hpp"

namespace {

constexpr std::size_t GET_FILE_BLOCK_SIZE = 5 * 1024 * 1024;

// Grava no disco a cada 100 pacotes (~11,7 KB), evitando escritas byte a byte
constexpr std::size_t PUT_WRITE_BATCH_BYTES = 100 * kcftp::Packet::DATA_MAX;

}  // namespace

namespace kcftp {

CommandService::CommandService(FileManagerService& files, PacketFactory& factory, StopAndWaitSender& sender, NetworkService& network)
    : files(files), factory(factory), sender(sender), network(network) {}

std::optional<Packet> CommandService::processPacket(const Packet& packet) {
    switch (packet.getType()) {
        case PacketType::CD:
            return handleCd(packet);
        case PacketType::LS:
            return handleLS(packet);
        case PacketType::GET:
            return handleGET(packet);
        case PacketType::PUT:
            return handlePUT(packet);
        default:
            return std::nullopt;
    }
}

std::optional<Packet> CommandService::handleCd(const Packet& packet) {
    if (packet.getSize() == 0) return errorResponse(packet, "CD sem tamanho fornecido.");

    std::string path(reinterpret_cast<const char*>(packet.getData().data()), packet.getSize());

    // tenta alterar o caminho, todas as validações ocorrem aqui, se der qualquer problema retorna erro
    try {
        files.set_current_path(path);
        return factory.criarOK(packet.getSequence());
    } catch (const std::exception& ex) {
        return errorResponse(packet, ex.what());
    }
}

std::optional<Packet> CommandService::handleLS(const Packet& packet) {
    std::string listing;  // Variável que salva o output inteiro da lista de arquivos
    try {
        listing = files.get_current_dir_files();
    } catch (const std::exception& ex) {
        return errorResponse(packet, ex.what());
    }

    Sequence sequence = packet.getSequence();
    if (sendData(listing.data(), listing.size(), sequence)) {
        network.sendPacket(factory.criarEND_TRANSMISSION(sequence));
    }
    return std::nullopt;
}

std::optional<Packet> CommandService::handleGET(const Packet& packet) {
    const std::string filename(reinterpret_cast<const char*>(packet.getData().data()), packet.getSize());
    std::string file_path;        // caminho do arquivo
    std::size_t file_size;        // tamanho do arquivo total
    std::vector<char> file_data;  // bytes do arquivo (vai até 5MB)
    try {
        file_path = files.resolve_file_path(filename);
        file_size = files.get_file_size(file_path);
        file_data = files.read_file_batch(file_path, 0, std::min(file_size, GET_FILE_BLOCK_SIZE));
    } catch (const std::exception& ex) {
        return errorResponse(packet, ex.what());
    }

    // Enviar o start transmission base e ajustar sequencia
    Sequence sequence = packet.getSequence();
    // O tamanho vai em bytes, como texto decimal no Data
    const std::string size_text = std::to_string(file_size);
    Data size_data{};
    for (std::size_t i = 0; i < size_text.size(); ++i) {
        size_data[i] = static_cast<std::byte>(size_text[i]);
    }
    const auto start = factory.criarSTART_TRANSMISSION(sequence, static_cast<Size>(size_text.size()), size_data);
    if (sender.sendAndWaitResponse(start).status != NetworkSendStatus::Completed)
        return std::nullopt;
    sequence = nextSequence(sequence);

    // Enviar os dados do file_data, mas sem o file_data crescer mt na memória
    std::size_t offset = 0;
    TransferProgress progress(file_size);
    bool data_send_result;
    while (offset < file_size) {
        // Se não leu dados antes do fim esperado, interrompe a transferência
        if (file_data.empty()) return std::nullopt;

        // Enviar os dados do arquivo na memória de agora nesse sendData
        data_send_result = sendData(file_data.data(), file_data.size(), sequence, &progress);
        if (!data_send_result) {
            return std::nullopt;
        }

        // Soma o offset com os dados já lidos do arquivo.
        offset += file_data.size();
        if (offset < file_size) {
            // Libera o bloco de dados de arquivo anterior antes de alocar o próximo
            {
                std::vector<char> empty_buffer;
                file_data.swap(empty_buffer);
            }
            try {
                file_data = files.read_file_batch(file_path, offset,
                                                  offset + std::min<std::size_t>(GET_FILE_BLOCK_SIZE, file_size - offset));
            } catch (const std::exception&) {
                return std::nullopt;
            }
        }
    }

    // Um arquivo vazio chega aqui sem enviar DATA
    const auto end = factory.criarEND_TRANSMISSION(sequence);
    if (sender.sendAndWaitResponse(end).status != NetworkSendStatus::Acknowledged) {
        std::cerr << "[GET] END não foi confirmado pelo cliente" << std::endl;
        return std::nullopt;
    }
    return std::nullopt;
}

std::optional<Packet> CommandService::waitClientPacket(const Address& client_mac) {
    // Cobre até 3 tentativas de retransmissão do cliente
    TimeoutService timeout{std::chrono::milliseconds(network.getTimeoutMs() * 3)};
    while (!timeout.expired()) {
        const auto remaining = timeout.remainingMilliseconds();
        if (remaining == 0) break;

        const auto received = network.receivePacket(remaining);
        if (received.status == PacketIoStatus::Timeout ||
            received.status == PacketIoStatus::SocketError ||
            received.status == PacketIoStatus::SocketClosed) {
            return std::nullopt;
        }
        // Pacote corrompido: ignora e espera a retransmissão do cliente
        if (received.status != PacketIoStatus::Ok || !received.packet) {
            continue;
        }

        // Aceita apenas pacotes vindos do cliente conectado nesta sessão
        if (received.packet->getAddresses().sender_address == client_mac) {
            return received.packet;
        }
    }
    return std::nullopt;
}

std::optional<Packet> CommandService::handlePUT(const Packet& packet) {
    if (packet.getSize() == 0) {
        return errorResponse(packet, "PUT sem nome de arquivo.");
    }

    const std::string filename(reinterpret_cast<const char*>(packet.getData().data()), packet.getSize());
    std::string file_path;
    try {
        // Garante que o destino fica dentro de ~/kcftp e cria o arquivo vazio
        file_path = files.resolve_output_path(filename);
        FileRepository::create(file_path, true);
    } catch (const std::exception& ex) {
        return errorResponse(packet, ex.what());
    }

    const Sequence put_seq = packet.getSequence();
    const Address client_mac = packet.getAddresses().sender_address;

    // Confirma o comando PUT com OK na mesma sequência do pedido
    if (network.sendPacket(factory.criarOK(put_seq)) != PacketIoStatus::Ok) {
        return std::nullopt;
    }

    // Aguarda o START_TRANSMISSION com o tamanho total do arquivo
    const Sequence start_seq = nextSequence(put_seq);
    std::size_t expected_size = 0;

    while (true) {
        const auto next_pkt = waitClientPacket(client_mac);
        if (!next_pkt) {
            std::cerr << "[PUT] Timeout aguardando START_TRANSMISSION" << std::endl;
            return std::nullopt;
        }

        // Se o primeiro OK se perdeu, o cliente reenvia PUT: confirmamos novamente
        if (next_pkt->getType() == PacketType::PUT && next_pkt->getSequence() == put_seq) {
            network.sendPacket(factory.criarOK(put_seq));
            continue;
        }

        if (next_pkt->getSequence() != start_seq ||
            next_pkt->getType() != PacketType::START_TRANSMISSION) {
            continue;
        }

        try {
            const std::string size_text(
                reinterpret_cast<const char*>(next_pkt->getData().data()),
                next_pkt->getSize());
            expected_size = std::stoull(size_text);
        } catch (const std::exception&) {
            return errorResponse(*next_pkt, "Tamanho inválido no START do PUT.");
        }

        // Confirma o START_TRANSMISSION com OK para liberar os pacotes DATA
        if (network.sendPacket(factory.criarOK(start_seq)) != PacketIoStatus::Ok) {
            return std::nullopt;
        }
        break;
    }

    if (!receivePutData(file_path, client_mac, start_seq, expected_size)) {
        std::cerr << "[PUT] Transferência interrompida antes da conclusão" << std::endl;
    }
    return std::nullopt;
}

bool CommandService::receivePutData(const std::string& file_path, const Address& client_mac,
                                    Sequence start_sequence, std::size_t expected_size) {
    Sequence last_accepted_seq = start_sequence;
    PacketType last_accepted_type = PacketType::START_TRANSMISSION;

    std::vector<std::byte> write_buffer;
    write_buffer.reserve(PUT_WRITE_BATCH_BYTES);
    std::size_t write_offset = 0;
    TransferProgress progress(expected_size);
    std::size_t total_received = 0;

    while (true) {
        const auto pkt = waitClientPacket(client_mac);
        if (!pkt) return false;

        // Pacote duplicado (o OK ou ACK anterior se perdeu): reconfirma sem regravar
        if (pkt->getSequence() == last_accepted_seq && pkt->getType() == last_accepted_type) {
            const Packet reply = (last_accepted_type == PacketType::START_TRANSMISSION)
                                     ? factory.criarOK(last_accepted_seq)
                                     : factory.criarACK(last_accepted_seq);
            if (network.sendPacket(reply) != PacketIoStatus::Ok) return false;
            continue;
        }

        // Ignora pacotes fora da próxima sequência esperada
        if (pkt->getSequence() != nextSequence(last_accepted_seq)) {
            continue;
        }

        if (pkt->getType() == PacketType::DATA) {
            if (network.sendPacket(factory.criarACK(pkt->getSequence())) != PacketIoStatus::Ok) {
                return false;
            }
            last_accepted_seq = pkt->getSequence();
            last_accepted_type = PacketType::DATA;

            const auto& payload = pkt->getData();
            write_buffer.insert(write_buffer.end(), payload.data(), payload.data() + pkt->getSize());
            total_received += pkt->getSize();
            progress.addTransferedBytes(pkt->getSize());

            // Descarrega no disco quando atingir o tamanho do lote
            if (write_buffer.size() >= PUT_WRITE_BATCH_BYTES) {
                try {
                    files.write_file_batch(file_path, write_offset, write_buffer);
                } catch (const std::exception&) {
                    return false;
                }
                write_offset += write_buffer.size();
                write_buffer.clear();
            }
            continue;
        }

        if (pkt->getType() == PacketType::END_TRANSMISSION) {
            // Grava os bytes restantes que ainda estavam no buffer
            if (!write_buffer.empty()) {
                try {
                    files.write_file_batch(file_path, write_offset, write_buffer);
                } catch (const std::exception&) {
                    return false;
                }
                write_offset += write_buffer.size();
                write_buffer.clear();
            }

            if (network.sendPacket(factory.criarACK(pkt->getSequence())) != PacketIoStatus::Ok) {
                return false;
            }
            return total_received == expected_size;
        }
    }
}

bool CommandService::sendData(const char* content, std::size_t size, Sequence& sequence, TransferProgress* progress) {
    // Guarda onde paramos no conteúdo, pra saber de onde começar o próximo pedaço
    std::size_t offset = 0;
    do {
        // Cada DATA leva até 117 bytes, o último pode ser menor
        // menor valor possível para no último pacote não precisar usar todos os 117 bytes no envio
        const auto count = std::min<std::size_t>(Packet::DATA_MAX, size - offset);
        Data data{};
        // Copia esse pedaço do conteúdo pro Data do pacote
        for (std::size_t i = 0; i < count; ++i)
            data[i] = static_cast<std::byte>(content[offset + i]);

        // Se não receber o ACK, para aqui e não manda o resto
        const auto data_packet = factory.criarDATA(sequence, static_cast<Size>(count), data);
        if (sender.sendAndWaitResponse(data_packet).status != NetworkSendStatus::Acknowledged)
            return false;
        if (progress) progress->addTransferedBytes(count);
        // Anda o tanto que enviou pra pegar o próximo pedaço
        offset += count;
        sequence = nextSequence(sequence);
    } while (offset < size);  // conteúdo vazio ainda manda um DATA de tamanho 0

    return true;
}

Packet CommandService::errorResponse(const Packet& request, const std::string& message) {
    Data data{};
    // Para cada caracter da mensagem é feita uma conversão para byte simples
    const auto count = std::min<std::size_t>(message.size(), Packet::DATA_MAX);
    for (std::size_t i = 0; i < count; i++) {
        data[i] = static_cast<std::byte>(message[i]);
    }
    return factory.criarERROR(request.getSequence(), static_cast<Size>(count), data);
}

}  // namespace kcftp
