#include "common/infra/network_status.hpp"

#include <ifaddrs.h>
#include <net/if.h>
#include <netpacket/packet.h>
#include <sys/socket.h>

#include <cstring>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace kcftp {

std::vector<NetworkStatus> NetworkStatus::allCards() {
    struct ifaddrs* ifaddr = nullptr;
    std::vector<NetworkStatus> vectorCards;

    // Aloca e guarda todas as placas
    if (getifaddrs(&ifaddr) == -1) {
        throw std::runtime_error("network_status.cpp ERRO ao executar getifaddrs para listar as placas de rede.");
    }

    // Percorre a lista encadeada de interfaces
    for (struct ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        // Testa se o endereço pertence à camada de enlace AF_PACKET
        if (ifa->ifa_addr != nullptr && ifa->ifa_addr->sa_family == AF_PACKET) {
            struct sockaddr_ll* sll = (struct sockaddr_ll*)ifa->ifa_addr;

            // Validando endereço MAC (tamanho 6 bytes)
            if (sll->sll_halen == 6) {
                std::string name = ifa->ifa_name;

                Address mac = {0};
                // Copia os 6 bytes do MAC do sistema para o Address
                std::memcpy(mac.data(), sll->sll_addr, 6);

                // Verifica o estado de conectividade pelas bandeiras (IFF_UP e IFF_RUNNING)
                bool connected = (ifa->ifa_flags & IFF_UP) && (ifa->ifa_flags & IFF_RUNNING);

                // Instancia o objeto dentro do ciclo para garantir que nasce limpo a cada iteração
                NetworkStatus cardTmp;
                cardTmp.setNetworkCardName(name);
                cardTmp.setMacAddress(mac);
                cardTmp.setIsConnected(connected);

                // Adiciona o objeto ao vetor
                vectorCards.push_back(cardTmp);
            }
        }
    }

    freeifaddrs(ifaddr);

    return vectorCards;
}
// Printa todas as placas de rede do vetor
void NetworkStatus::printAllCards(const std::vector<NetworkStatus>& cards) {
    std::cout << std::left << std::setw(28) << "Interface"
              << std::setw(20) << "Endereço MAC"
              << std::setw(15) << "Estado" << std::endl;
    std::cout << std::string(63, '-') << std::endl;

    for (const kcftp::NetworkStatus& card : cards) {
        // imprime o nome da interface
        std::cout << std::left << std::setw(28) << card.getNetworkCardName();

        // pega o MAC
        Address mac = card.getMacAddress(); //retornando erro,*****

        // ativa o modo hexadecimal e preencho com 0 apenas os do MAC
        std::cout << std::hex << std::setfill('0');

        //imprime os 6 bytes
        for (size_t i = 0; i < 6; ++i) {
            std::cout << std::setw(2) << (int)mac[i];
            if (i < 5)
                std::cout << ":";
        }

        // 4. Reseta para decimal e MUITO IMPORTANTE: devolve o setfill para espaço (' ')
        std::cout << std::dec << std::setfill(' ') << "   ";

        // 5. Mostra o estado de conectividade
        std::string status = card.getIsConnected() ? "Conectado" : "Desconectado";
        std::cout << status << std::endl;
    }
}
}  // namespace kcftp