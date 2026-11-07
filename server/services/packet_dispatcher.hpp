#pragma once

#include "common/infra/network/network_service.hpp"
#include "common/models/states/app_state.hpp"
#include "server/services/command_service.hpp"
#include "server/services/sync_service.hpp"

namespace kcftp {

class PacketDispatcher {
public:
    PacketDispatcher(NetworkService& network, SyncService& sync,
                     CommandService& commands, const AppState& state);

    void listenPacketsLoop();

private:
    // Checa se o pacote realmente é para esse endereço ou se é BROADCAST (para sync)
    bool addressed_to_this_host(const Packet& packet) const;
    bool has_valid_packet(const PacketReceiveResult& result) const;
    bool is_command_for_this_session(const Packet& packet) const;
    bool send_packet(const Packet& packet);

    NetworkService& network;
    SyncService& sync;
    CommandService& commands;
    const AppState& state;
};

}  // namespace kcftp
