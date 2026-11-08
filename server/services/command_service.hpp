#pragma once

#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/protocol/packet_factory.hpp"
#include "common/infra/file/file_manager_service.hpp"
#include <optional>
#include <string>

namespace kcftp {

class CommandService {
    public:
        CommandService(FileManagerService& files, PacketFactory& factory, StopAndWaitSender& sender, NetworkService& network);

        // CD devolve uma resposta; LS envia os pacotes e não devolve resposta extra
        std::optional<Packet> processPacket(const Packet& packet);

    private:
        FileManagerService& files;
        PacketFactory& factory;
        StopAndWaitSender& sender;
        NetworkService& network;

        std::optional<Packet> handleCd(const Packet& packet);
        std::optional<Packet> handleLS(const Packet& packet);
        bool sendData(const std::string& content, Sequence sequence);
        Packet errorResponse(const Packet& request, const std::string& message);
};

}  // namespace kcftp
