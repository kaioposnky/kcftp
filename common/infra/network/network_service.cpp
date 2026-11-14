#include "common/infra/network/network_service.hpp"
#include "common/infra/socket/raw_socket.hpp"

#include <chrono>
#include <exception>
#include <optional>
#include <thread>

namespace kcftp {

bool NetworkService::recoverSocket() {
    // Tenta reabrir o socket até o prazo de timeout acabar
    while (!timeout.expired()) {
        if (socket.reopen()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return socket.is_open();
}

bool NetworkService::ensureOpen() {
    // Socket aberto não precisa mexer; fechado tenta recuperar no mesmo prazo
    if (socket.is_open()) return true;
    return recoverSocket();
}

PacketIoStatus NetworkService::sendPacket(const Packet& packet) {
    timeout.restart(std::chrono::milliseconds(getTimeoutMs()));
    if (!ensureOpen()) return PacketIoStatus::SocketClosed;

    std::byte buffer[Packet::MAX_PACKET_SIZE]{};
    std::size_t size;
    // salvar tamanho do pacote, salvar no buffer e checar erro de codec antes de serializar
    try {
        size = codec.serializePacket(packet, buffer, sizeof(buffer));
    } catch (const std::exception&) {
        return PacketIoStatus::CodecError;
    }

    while (true) {
        const auto sent = socket.sendFrame(buffer, size);
        if (sent.status == SocketStatus::Ok && sent.size == size) return PacketIoStatus::Ok;
        // interface de rede está desconectada, espera ficar disponível novamente
        // caso para quando cabo for desconectado aguardar a reconexão
        if (sent.status == SocketStatus::Retry) {
            if (timeout.expired()) return PacketIoStatus::Timeout;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }
        if (!socket.is_open()) {
            if (!recoverSocket()) return PacketIoStatus::SocketClosed;
            continue;
        }
        return PacketIoStatus::SocketError;
    }
}

PacketReceiveResult NetworkService::receivePacket(std::uint32_t timeout_ms) {
    timeout.restart(std::chrono::milliseconds(timeout_ms == 0 ? getTimeoutMs() : timeout_ms));
    if (!ensureOpen()) return {PacketIoStatus::SocketClosed, std::nullopt, 0};

    std::byte buffer[Packet::MAX_PACKET_SIZE]{};

    // Tratamento de cada caso, timeout, erro de socket, exceção de pacote inválido
    while (!timeout.expired()) {
        const auto received = socket.recvFrame(
            buffer, sizeof(buffer), timeout.remainingMilliseconds());
        if (received.status == SocketStatus::Retry) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }
        if (received.status == SocketStatus::Error && !socket.is_open()) {
            if (!recoverSocket()) return {PacketIoStatus::SocketClosed, std::nullopt, 0};
            continue;
        }
        if (received.status == SocketStatus::Timeout) return {PacketIoStatus::Timeout, std::nullopt, 0};
        if (received.status != SocketStatus::Ok) return {PacketIoStatus::SocketError, std::nullopt, 0};
        try {
            const auto packet = codec.deserializePacket(buffer, received.size);
            return {PacketIoStatus::Ok, packet, received.size};
        } catch (const std::exception&) {
            return {PacketIoStatus::InvalidPacket, std::nullopt, received.size};
        }
    }
    return {PacketIoStatus::Timeout, std::nullopt, 0};
}

}  // namespace kcftp
