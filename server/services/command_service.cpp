#include "server/services/command_service.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>

namespace kcftp {

CommandService::CommandService(FileManagerService& files, PacketFactory& factory)
    : factory(factory), files(files) {}

CommandResult CommandService::processPacket(const Packet& packet) {
    const Packet ack = factory.criarACK(packet.getSequence());
    const auto response = dispatch(packet);
    return {ack, response};
}

std::optional<Packet> CommandService::dispatch(const Packet& packet) {
    switch (packet.getType()) {
        case PacketType::CD:
            return handleCd(packet);

        case PacketType::LS:
        case PacketType::GET:
        case PacketType::PUT:
        default:
            // LS, GET e PUT entram nos próximos passos.
            return std::nullopt;
    }
}

std::optional<Packet> CommandService::handleCd(const Packet& packet) {
    if (packet.getSize() == 0) return errorResponse(packet, "CD sem tamanho fornecido.");

    std::string path(reinterpret_cast<const char*>(packet.getData().data()), packet.getSize());

    // tenta alterar o caminho, todas as validações ocorrem aqui, se der qualquer problema retorna erro
    try {
        files.set_current_path(path);
        return factory.criarOK(nextSequence(packet));
    } catch (const std::exception& ex) {
        return errorResponse(packet, ex.what());
    }
}

Sequence CommandService::nextSequence(const Packet& request) {
    // seq+1 mod 16 (sempre fornece uma sequência válida)
    return static_cast<Sequence>((request.getSequence() + 1) & 0x0F);
}

Packet CommandService::errorResponse(const Packet& request, const std::string& message) {
    Data data{};
    // Para cada caracter da mensagem é feita uma conversão para byte simples
    const auto count = std::min<std::size_t>(message.size(), Packet::DATA_MAX);
    for (std::size_t i = 0; i < count; i++) {
        data[i] = static_cast<std::byte>(message[i]);
    }
    return factory.criarERROR(nextSequence(request), static_cast<Size>(count), data);
}

}  // namespace kcftp
