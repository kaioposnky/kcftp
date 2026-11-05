#include "common/infra/network/network_service.hpp"

#include <exception>

namespace kcftp {

PacketIoStatus NetworkService::sendPacket(const Packet& packet) {
    // validação do socket aberto
    if (!socket.is_open()) return PacketIoStatus::SocketClosed;

    std::byte buffer[Packet::MAX_PACKET_SIZE]{};
    std::size_t size;
    // salvar tamanho do pacote, salvar no buffer e checar erro de codec antes de serializar
    try {
        size = codec.serializePacket(packet, buffer, sizeof(buffer));
    } catch (const std::exception&) {
        return PacketIoStatus::CodecError;
    }
    // Envio do pacote, com buffer e o tamanho dele
    const auto sent = socket.sendFrame(buffer, size);
    // Valida se socket conseguiu enviar o pacote com sucesso
    if (sent.status != SocketStatus::Ok || sent.size != size) {
        return PacketIoStatus::SocketError;
    }
    return PacketIoStatus::Ok;
}

PacketReceiveResult NetworkService::receivePacket(std::uint32_t timeout_ms) {
    // validação do socket aberto
    if (!socket.is_open()) return {PacketIoStatus::SocketClosed, std::nullopt, 0};

    std::byte buffer[Packet::MAX_PACKET_SIZE]{};

    // Tratamento de cada caso, timeout, erro de socket, exceção de pacote inválido
    const auto received = socket.recvFrame(buffer, sizeof(buffer), timeout_ms);
    if (received.status == SocketStatus::Timeout) return {PacketIoStatus::Timeout, std::nullopt, 0};
    if (received.status != SocketStatus::Ok) return {PacketIoStatus::SocketError, std::nullopt, 0};
    try {
        const auto packet = codec.deserializePacket(buffer, received.size);
        return {PacketIoStatus::Ok, packet, received.size};
    } catch (const std::exception&) {
        return {PacketIoStatus::InvalidPacket, std::nullopt, received.size};
    }
}

}  // namespace kcftp
