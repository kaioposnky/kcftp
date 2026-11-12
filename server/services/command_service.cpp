#include "server/services/command_service.hpp"

#include <algorithm>
#include <exception>
#include <iostream>
#include <vector>

namespace {

    constexpr std::size_t GET_FILE_BLOCK_SIZE = 5 * 1024 * 1024;

}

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
    std::string listing; // Variável que salva o output inteiro da lista de arquivos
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
    std::string file_path; // caminho do arquivo
    std::size_t file_size; // tamanho do arquivo total
    std::vector<char> file_data; // bytes do arquivo (vai até 5MB)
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
    bool data_send_result;
    while (offset < file_size) {
        // Se não leu dados antes do fim esperado, interrompe a transferência
        if (file_data.empty()) return std::nullopt;

        // Enviar os dados do arquivo na memória de agora nesse sendData
        data_send_result = sendData(file_data.data(), file_data.size(), sequence);
        if (!data_send_result){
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

bool CommandService::sendData(const char* content, std::size_t size, Sequence& sequence) {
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
        // Anda o tanto que enviou pra pegar o próximo pedaço
        offset += count;
        sequence = nextSequence(sequence);
    } while (offset < size); // conteúdo vazio ainda manda um DATA de tamanho 0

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
