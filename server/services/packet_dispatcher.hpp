#pragma once

#include "common/infra/network/network_service.hpp"
#include "server/services/sync_service.hpp"

namespace kcftp {

class PacketDispatcher {
public:
    PacketDispatcher(NetworkService& network, SyncService& sync);

    PacketIoStatus listenPacketsLoop();

private:
    NetworkService& network;
    SyncService& sync;
};

}  // namespace kcftp
