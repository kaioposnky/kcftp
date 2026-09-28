#pragma once
#include <ifaddrs.h>
#include <net/if.h>
#include <netpacket/packet.h>
#include <sys/socket.h>

#include <cstring>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "common/protocol/packet.hpp"

namespace kcftp {

class NetworkStatus {
   private:
    std::string networkCardName;
    Address macAddress;
    bool isConnected = false;

   public:
    NetworkStatus() = default;

    // Construtor para inicializar facilmente os dados da placa
    NetworkStatus(std::string name, Address mac, bool connected)
        : networkCardName(std::move(name)), macAddress(mac), isConnected(connected) {}

    // GETTERS
    std::string getNetworkCardName() const {
        return this->networkCardName;
    }

    Address getMacAddress() const {
        return this->macAddress;
    }

    bool getIsConnected() const {
        return this->isConnected;
    }


    // SETTERS
    void setNetworkCardName(const std::string& name) {
        this->networkCardName = name;
    }

    void setMacAddress(const Address& macAddress) {
        this->macAddress = macAddress;
    }

    void setIsConnected(bool connected) {
        this->isConnected = connected;
    }

    // retorna um vetor de objetoscom as devidas placas
    static std::vector<NetworkStatus> allCards();

    // printa asplacas
    static void printAllCards(const std::vector<NetworkStatus>& cards);
};
}  // namespace kcftp
