#include "server/services/command_service.hpp"

#include <algorithm>
#include <exception>

namespace kcftp {

CommandService::CommandService(FileManagerService& files, PacketFactory& factory, StopAndWaitSender& sender)
    : files(files), factory(factory), sender(sender) {}

std::optional<Packet> CommandService::processPacket(const Packet& packet) {
    switch (packet.getType()) {
        case PacketType::CD:
            return handleCd(packet);
        case PacketType::LS:
            return handleLS(packet);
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

    sendData(listing, packet.getSequence());
    return std::nullopt;
}

bool CommandService::sendData(const std::string& content, Sequence sequence) {
    // Cada pacote precisa ser confirmado antes de enviar o próximo
    const auto start = factory.criarSTART_TRANSMISSION(sequence);
    if (sender.sendAndWaitResponse(start).status != NetworkSendStatus::Acknowledged){
        return false;
    }

    // Guarda onde paramos no conteúdo, pra saber de onde começar o próximo pedaço
    std::size_t offset = 0;
    do {
        // Cada DATA leva até 117 bytes, o último pode ser menor
        sequence = nextSequence(sequence);
        // menor valor possível para no último pacote não precisar usar todos os 117 bytes no envio
        const auto count = std::min<std::size_t>(Packet::DATA_MAX, content.size() - offset);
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
    } while (offset < content.size()); // conteúdo vazio ainda manda um DATA de tamanho 0

    // Acabou o conteúdo, manda END e espera o ACK
    sequence = nextSequence(sequence);
    const auto end = factory.criarEND_TRANSMISSION(sequence);
    return sender.sendAndWaitResponse(end).status == NetworkSendStatus::Acknowledged;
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
