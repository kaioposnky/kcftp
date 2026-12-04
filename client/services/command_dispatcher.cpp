#include "client/services/command_dispatcher.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <exception>
#include <optional>
#include <string>

#include "common/infra/network/network_service.hpp"
#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/infra/transfer_progress.hpp"
#include "common/infra/timeout/timeout_service.hpp"
#include "common/protocol/packet.hpp"

namespace kcftp {

namespace {

// Teto da listagem juntada no cliente
constexpr std::size_t MAX_LISTING_SIZE = 1024 * 1024;
// Reenvios do cliente quando a resposta não chega; também é o multiplicador
// de espera padrão por um pacote fora do GET (3*timeout).
constexpr std::size_t MAX_RECEIVE_ATTEMPTS = 3;
// O servidor retransmite em 1*timeout, 3*timeout e 6*timeout; a última tentativa
// sai em 6*timeout. Durante o GET, o cliente espera 7*timeout para não desistir antes dela.
constexpr std::size_t GET_TRANSFER_TIMEOUT_MULTIPLIER = 7;

}  // namespace

CommandDispatcher::CommandDispatcher(AppState& state, PacketFactory& factory, StopAndWaitSender& sender,
                                     NetworkService& network, Sequence sequence)
    : factory(factory), state(state), sender(sender), network(network), sequence(sequence) {}

NetworkSendResponse CommandDispatcher::changeDirectory(const std::string& path) {
    // O caminho precisa caber inteiro no Data do comando
    if (path.empty() || path.size() > Packet::DATA_MAX) {
        return {NetworkSendStatus::ProtocolError, 0, "O caminho deve ter entre 1 e 117 bytes!"};
    }

    Data data{};
    // Copia o caminho no Data
    std::memcpy(data.data(), path.data(), path.size());
    const Packet cd_request = factory.criarCD(getSequence(), static_cast<Size>(path.size()), data);
    // Envia o pacote e aguarda a resposta
    return sender.sendAndWaitResponse(cd_request);
}

PacketReceiveResult CommandDispatcher::waitServerPacket(const Addresses& addresses,
                                                        std::size_t timeout_multiplier) {
    TimeoutService timeout{std::chrono::milliseconds(network.getTimeoutMs() * timeout_multiplier)};
    while (!timeout.expired()) {
        const auto remaining = timeout.remainingMilliseconds();
        // Receber com 0 usaria o timeout padrão do socket
        if (remaining == 0) break;
        auto received = network.receivePacket(remaining);
        // Timeout, pacote corrompido e erro de socket voltam para quem chamou decidir
        if (received.status != PacketIoStatus::Ok) return received;

        // Só aceita pacote do servidor da sessão destinado a este cliente
        const auto& brightness = received.packet->getAddresses();
        if (brightness.sender_address == addresses.receiver_address &&
            brightness.receiver_address == addresses.sender_address) {
            return received;
        }
    }
    return {PacketIoStatus::Timeout, std::nullopt, 0};
}

PacketReceiveResult CommandDispatcher::waitAndRetransmitPacket(const Packet& request) {
    for (std::size_t i = 0; i < MAX_RECEIVE_ATTEMPTS; ++i) {
        // Envia o pedido e espera a resposta
        if (network.sendPacket(request) != PacketIoStatus::Ok) {
            return {PacketIoStatus::SocketError, std::nullopt, 0};
        }
        const auto received = waitServerPacket(request.getAddresses(), MAX_RECEIVE_ATTEMPTS);
        // Se a resposta chegou, devolve sem retransmitir
        if (received.status == PacketIoStatus::Ok) return received;
        // Erro de socket não adianta retransmitir
        if (received.status == PacketIoStatus::SocketError || received.status == PacketIoStatus::SocketClosed) {
            return received;
        }
        // Timeout ou pacote inválido: continua na próxima iteração
    }
    // Tentativas esgotadas, retorna timeout
    return {PacketIoStatus::Timeout, std::nullopt, 0};
}

PacketResult CommandDispatcher::handleSendPacket(const Addresses& addresses, const Packet& packet,
                                             Sequence& last_sequence, PacketType& last_packet_type,
                                             bool ack_end) {
    // Se o ACK se perdeu, confirma o pacote anterior sem copiar os dados de novo
    if (packet.matchesExpected(addresses.receiver_address, addresses.sender_address, last_sequence) &&
        packet.getType() == last_packet_type) {
        const Packet response = last_packet_type == PacketType::START_TRANSMISSION
                                    ? factory.criarOK(last_sequence)
                                    : factory.criarACK(last_sequence);
        const auto ack_status = network.sendPacket(response);
        // Sem ACK confirmado, o servidor retransmite de novo quando a interface voltar
        if (ack_status == PacketIoStatus::Timeout) return PacketResult::Ignored;
        if (ack_status != PacketIoStatus::Ok) return PacketResult::SocketError;
        return PacketResult::Ignored;
    }
    // Sequência errada, ignora e espera o próximo pacote
    if (!packet.matchesExpected(addresses.receiver_address, addresses.sender_address,
                                nextSequence(last_sequence))) {
        return PacketResult::Ignored;
    }
    // Tipo inesperado, ignora e espera o próximo pacote
    if (packet.getType() != PacketType::DATA && packet.getType() != PacketType::END_TRANSMISSION) {
        return PacketResult::Ignored;
    }
    if (packet.getType() == PacketType::DATA) {
        const auto ack_status = network.sendPacket(factory.criarACK(packet.getSequence()));
        // Se o ACK não saiu porque a interface caiu, espera a retransmissão do DATA
        if (ack_status == PacketIoStatus::Timeout) return PacketResult::Ignored;
        if (ack_status != PacketIoStatus::Ok) return PacketResult::SocketError;
        last_sequence = packet.getSequence();
        last_packet_type = PacketType::DATA;
        return PacketResult::Data;
    }
    // END_TRANSMISSION
    if (ack_end) {
        const auto ack_status = network.sendPacket(factory.criarACK(packet.getSequence()));
        // Mesmo caso do DATA: o servidor retransmite o END quando a interface voltar
        if (ack_status == PacketIoStatus::Timeout) return PacketResult::Ignored;
        if (ack_status != PacketIoStatus::Ok) return PacketResult::SocketError;
    }
    last_sequence = packet.getSequence();
    last_packet_type = PacketType::END_TRANSMISSION;
    sequence.after(packet.getSequence());
    return PacketResult::End;
}

ListDirectoryResult CommandDispatcher::listDirectory() {
    const Packet& request = factory.criarLS(getSequence());

    // O sender retransmite o pedido e espera DATA ou ERROR
    const auto result = sender.sendAndWaitResponse(request);
    // Aqui retorno erro de protocolo porque não deveria retornar nem OK nem ACK
    if (result.status == NetworkSendStatus::Completed || result.status == NetworkSendStatus::Acknowledged) {
        return {NetworkSendStatus::ProtocolError, "", result.message};
    }
    if (result.status != NetworkSendStatus::Started || !result.packet) {
        return {result.status, "", result.message};
    }
    return receiveData2(request, *result.packet);
}

DownloadStartResult CommandDispatcher::startFileDownload(const std::string& filename) {
    // validação do nome do arquivo
    if (filename.empty() || filename.size() > Packet::DATA_MAX) {
        return {NetworkSendStatus::ProtocolError, 0, 0, "O nome do arquivo deve ter entre 1 e 117 bytes!"};
    }

    Size size = static_cast<Size>(filename.size());

    Data data{};
    // Copia o caminho no Data
    std::memcpy(data.data(), filename.data(), filename.size());
    const Packet& request = factory.criarGET(getSequence(), size, data);
    const auto& response = waitAndRetransmitPacket(request);

    if (response.status == PacketIoStatus::Timeout) {
        return {NetworkSendStatus::Timeout, 0, 0, "Tempo expirado ao obter START do GET!"};
    }

    if (response.status != PacketIoStatus::Ok || !response.packet) {
        return {NetworkSendStatus::SocketError, 0, 0, "Falha ao receber resposta do GET!"};
    }

    // valida que recebeu um start transmission de fato e não outra coisa e a sequência
    if (response.packet->getType() == PacketType::ERROR &&
        response.packet->getSequence() == request.getSequence()) {
        const auto& error_data = response.packet->getData();
        const std::string error_msg(reinterpret_cast<const char*>(error_data.data()),
                                    response.packet->getSize());
        return {NetworkSendStatus::RemoteError, 0, 0, error_msg};
    }
    if (response.packet->getType() != PacketType::START_TRANSMISSION ||
        response.packet->getSequence() != request.getSequence()){
        return {NetworkSendStatus::ProtocolError, 0, 0, "Falha ao obter START_TRANSMISSION!"};
    }

    // Pega os bytes do dado do START que contém o tamanho do arquivo e transforma em size_t (magia)
    const auto& packet = *response.packet;
    const auto& packet_data = packet.getData();

    // converte em string para garantir o caractere '\0' no final do texto
    const std::string formatted_text(
        reinterpret_cast<const char*>(packet_data.data()), // char*
        packet.getSize() // tamanho total da string que vai gerar a partir do data
    );

    // tamanho do arquivo final
    size_t file_size;

    try{
        file_size = std::stoull(formatted_text);
    } catch (const std::exception& e){
        std::string error_msg = "Falha ao processar tamanho do arquivo: ";
        error_msg += e.what();
        return {NetworkSendStatus::ProtocolError, 0, 0, error_msg};
    }

    const Packet& ok = factory.criarOK(response.packet->getSequence());
    const auto& ok_result = network.sendPacket(ok);

    // Se o OK se perder, o servidor retransmite o START e o cliente confirma
    // de novo no laço de dados. Só erro de socket encerra aqui.
    if (ok_result != PacketIoStatus::Ok && ok_result != PacketIoStatus::Timeout) {
        return {NetworkSendStatus::SocketError, 0, 0, "Falha ao enviar OK!"};
    }

    // Retornamos o tamanho do arquivo e que conseguimos iniciar o download
    return {NetworkSendStatus::Started, file_size, request.getSequence(), "Download do arquivo iniciado com sucesso! Tamanho total: " + std::to_string(file_size)};
}

DownloadChunkResult CommandDispatcher::downloadFileChunk(std::vector<std::byte>& buffer, size_t read_amount,
                                                        Sequence last_sequence, PacketType& last_packet_type) {
    // Addresses da sessão vêm do AppState usado pela factory
    const Addresses addresses(state.get_remote_mac_address(), state.get_local_mac_address());
    size_t i = 0;
    size_t bytes_read = 0;

    // Loop para ler N pacotes de salvar no buffer
    while (true) {
        // A espera cobre as tentativas progressivas do servidor durante a queda do cabo
        const auto response = waitServerPacket(addresses, GET_TRANSFER_TIMEOUT_MULTIPLIER);

        if (response.status == PacketIoStatus::Timeout) {
            return {NetworkSendStatus::Timeout, bytes_read, last_sequence, i, "Tempo expirado ao obter dados!"};
        }

        if (response.status == PacketIoStatus::InvalidPacket) {
            continue;  // Pacote inválido, espera timeout do servidor
        }

        if (response.status != PacketIoStatus::Ok || !response.packet) {
            return {NetworkSendStatus::SocketError, bytes_read, last_sequence, i, "Falha ao receber resposta de dados do GET!"};
        }

        // Teoricamente é o pacote que o servidor nos enviou,
        // aqui pode ser DATA ou END_TRANSMISSION apenas
        const Packet& packet = *response.packet;
        const PacketResult result = handleSendPacket(addresses, packet, last_sequence, last_packet_type, true);

        // Erro de socket ao confirmar, aborta
        if (result == PacketResult::SocketError) {
            return {NetworkSendStatus::SocketError, bytes_read, last_sequence, i, "Falha ao confirmar pacote do GET!"};
        }
        // Ignorado (duplicata, sequência ou tipo inesperado), espera o próximo
        if (result == PacketResult::Ignored) {
            continue;
        }
        // Chegou no fim ou da transmissão, retorna qnt de bytes lidos e que foi completado
        if (result == PacketResult::End) {
            return {NetworkSendStatus::Completed, bytes_read, last_sequence, i, "Todas as partes do arquivo obtidas com sucesso!"};
        }
        // Se chegou novo dado, escreve no buffer
        if (result == PacketResult::Data) {
            // Escreve os dados do pacote no buffer (esse auto& foi mágico)
            const auto& data = packet.getData();
            buffer.insert(buffer.end(), data.data(), data.data() + packet.getSize());
            bytes_read += packet.getSize();
            i++;
            // verifica se chegou no fim do recebimento
            if (i >= read_amount) {
                return {NetworkSendStatus::ChunkReceived, bytes_read, last_sequence, i, "Partes do arquivo obtidas com sucesso!"};
            }
        }
    }
}

ListDirectoryResult CommandDispatcher::receiveData2(const Packet& request, const Packet& first) {
    // O primeiro DATA responde ao LS e usa a sequência do pedido
    std::string content;
    content.reserve(256);
    content.append(reinterpret_cast<const char*>(first.getData().data()), first.getSize());
    if (network.sendPacket(factory.criarACK(first.getSequence())) != PacketIoStatus::Ok) {
        return {NetworkSendStatus::SocketError, "", "Falha ao confirmar DATA!"};
    }
    Sequence last_sequence = first.getSequence();
    PacketType last_packet_type = PacketType::DATA;

    // Loop para receber os dados
    while (true) {
        // Ler os dados retornados
        const auto response = waitServerPacket(request.getAddresses(), MAX_RECEIVE_ATTEMPTS);

        if (response.status == PacketIoStatus::Timeout) {
            return {NetworkSendStatus::Timeout, "", "Tempo expirado ao obter dados!"};
        }

        if (response.status == PacketIoStatus::InvalidPacket) {
            continue;  // Pacote inválido, espera timeout do servidor
        }

        if (response.status != PacketIoStatus::Ok || !response.packet) {
            return {NetworkSendStatus::SocketError, "", "Falha ao receber resposta do LS!"};
        }
        // Teoricamente é o pacote que o servidor nos enviou,
        // aqui pode ser DATA ou END_TRANSMISSION apenas
        const Packet& packet = *response.packet;
        const PacketResult result = handleSendPacket(request.getAddresses(), packet, last_sequence, last_packet_type, false);

        // Erro de socket ao confirmar, aborta
        if (result == PacketResult::SocketError) {
            return {NetworkSendStatus::SocketError, "", "Falha ao confirmar pacote do LS!"};
        }
        // Ignorado (duplicata, sequência ou tipo inesperado), espera o próximo
        if (result == PacketResult::Ignored) {
            continue;
        }
        // Chegou no fim, retorna o conteúdo
        if (result == PacketResult::End) {
            return {NetworkSendStatus::Completed, std::move(content), ""};
        }
        // Se chegou novo dado, escreve no buffer
        if (result == PacketResult::Data) {
            if (packet.getSize() + content.size() > MAX_LISTING_SIZE)
                return {NetworkSendStatus::ProtocolError, "", "A lista do diretório excede 1 MB"};
            // Traduz os bytes do Data do pacote para string para colocar no conteúdo do ls
            content.append(reinterpret_cast<const char*>(packet.getData().data()), packet.getSize());
        }
    }
}

NetworkSendResponse CommandDispatcher::startFileUpload(const std::string& remote_filename, std::size_t file_size) {
    // O nome do arquivo precisa caber inteiro no Data do comando PUT (1 a 117 bytes)
    if (remote_filename.empty() || remote_filename.size() > Packet::DATA_MAX) {
        return {NetworkSendStatus::ProtocolError, 0, "O nome do arquivo deve ter entre 1 e 117 bytes!"};
    }

    // 1. Envia o comando PUT e espera OK (ou ERROR se o servidor recusar o caminho)
    Data name_data{};
    std::memcpy(name_data.data(), remote_filename.data(), remote_filename.size());
    const Packet put_request = factory.criarPUT(
        getSequence(), static_cast<Size>(remote_filename.size()), name_data);

    const auto put_response = sender.sendAndWaitResponse(put_request);
    if (put_response.status != NetworkSendStatus::Completed) {
        return put_response;
    }

    // 2. Envia START_TRANSMISSION com o tamanho total em texto decimal e espera OK
    const std::string size_text = std::to_string(file_size);
    if (size_text.size() > Packet::DATA_MAX) {
        return {NetworkSendStatus::ProtocolError, 0, "Tamanho de arquivo excede o limite do pacote."};
    }

    Data size_data{};
    std::memcpy(size_data.data(), size_text.data(), size_text.size());
    const Packet start_request = factory.criarSTART_TRANSMISSION(
        getSequence(), static_cast<Size>(size_text.size()), size_data);

    return sender.sendAndWaitResponse(start_request);
}

NetworkSendResponse CommandDispatcher::uploadFileBlock(const std::vector<char>& block, TransferProgress& progress) {
    std::size_t offset = 0;
    while (offset < block.size()) {
        // Cada pacote DATA transporta no máximo 117 bytes
        const std::size_t count = std::min<std::size_t>(Packet::DATA_MAX, block.size() - offset);

        Data payload{};
        for (std::size_t i = 0; i < count; ++i) {
            payload[i] = static_cast<std::byte>(block[offset + i]);
        }

        // Envia o pedaço e bloqueia no para-e-espera até receber o ACK do servidor
        const Packet data_packet = factory.criarDATA(
            getSequence(), static_cast<Size>(count), payload);
        const auto data_response = sender.sendAndWaitResponse(data_packet);

        if (data_response.status != NetworkSendStatus::Acknowledged) {
            return data_response;
        }

        offset += count;
        progress.addTransferedBytes(count);
    }

    return {NetworkSendStatus::Acknowledged, block.size(), "Bloco enviado com sucesso."};
}

NetworkSendResponse CommandDispatcher::finishFileUpload() {
    // Envia END_TRANSMISSION e exige o ACK obrigatório de encerramento
    const Packet end_request = factory.criarEND_TRANSMISSION(getSequence());
    return sender.sendAndWaitResponse(end_request);
}

Sequence CommandDispatcher::getSequence() {
    return sequence.take();
}

}  // namespace kcftp
