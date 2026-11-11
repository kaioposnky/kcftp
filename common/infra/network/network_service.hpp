#pragma once
#include "common/infra/codec/packet_codec.hpp"
#include "common/infra/socket/raw_socket.hpp"
#include "common/infra/timeout/timeout_service.hpp"
#include <cstdint>
#include <optional>

namespace kcftp {

enum class PacketIoStatus { Ok, Timeout, InvalidPacket, SocketClosed, SocketError, CodecError };

struct PacketReceiveResult {
    PacketIoStatus status;
    std::optional<Packet> packet;
    std::size_t size;
};

class NetworkService {
public:
    NetworkService(RawSocket& socket, PacketCodec& codec)
        : socket(socket), codec(codec), timeout{std::chrono::milliseconds(socket.getTimeoutMs())} {}
    PacketIoStatus sendPacket(const Packet& packet);
    PacketReceiveResult receivePacket(std::uint32_t timeout_ms = 0);
    std::uint32_t getTimeoutMs() const { return socket.getTimeoutMs(); }
    bool isOpen() const { return socket.is_open(); }
    bool reopen() { return socket.reopen(); }
    bool ensureOpen();

private:
    bool recoverSocket();
    RawSocket& socket;
    PacketCodec& codec;
    TimeoutService timeout;
};



}  // namespace kcftp
