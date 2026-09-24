#pragma once
#include <packet.hpp>

class NetworkService {
public:
    kcftp::Address getMac();
    kcftp::Address getNetworkCardName();

};
