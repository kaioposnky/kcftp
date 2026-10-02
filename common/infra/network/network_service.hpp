#pragma once
#include "common/protocol/packet.hpp"

namespace kcftp {

class NetworkService {
public:
    Address getMac();
    Address getNetworkCardName();

};

}  // namespace kcftp
