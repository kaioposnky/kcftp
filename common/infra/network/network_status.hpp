#pragma once

#include <optional>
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

    bool getConnected() const {
        return this->isConnected;
    }

    // SETTERS
    void setNetworkCardName(const std::string& name) {
        this->networkCardName = name;
    }

    void setMacAddress(const Address& macAddress) {
        this->macAddress = macAddress;
    }

    void setConnected(bool connected) {
        this->isConnected = connected;
    }

    // retorna um vetor de objetos com as TODAS as placas de rede
    static std::vector<NetworkStatus> allCards();

    // Busca uma placa pelo nome e retorna vazio se não existir
    static std::optional<NetworkStatus> findCard(const std::string& name);

    // func dedicada a imprimir os dados de uma UNICA placa
    static void printCard(const NetworkStatus& card);

    // printa TODAS as placas
    static void printAllCards(const std::vector<NetworkStatus>& cards);
};
}  // namespace kcftp
