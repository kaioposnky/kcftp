#include <iostream>

#include "network_status.hpp"  // ✅ Apenas o nome do ficheiro, pois estão na mesma pasta

int main() {
    std::cout << "===teste placa de rede ===" << std::endl;

    try {
        std::vector<kcftp::NetworkStatus> cards = kcftp::NetworkStatus::allCards();

        std::cout << "Foram detetadas " << cards.size() << " placa(s) de rede física(s).\n"
                  << std::endl;
        // 2. Usa a nossa função utilitária para imprimir tudo formatado em tabela no ecrã
        kcftp::NetworkStatus::printAllCards(cards);

    } catch (const std::exception& e) {
        // Se algo correr mal (ex: falha no getifaddrs), apanhamos o erro de forma elegante
        std::cerr << "❌ Erro detetado: " << e.what() << std::endl;
        return 1;
    }

    std::cout << "\n=== ✅ Teste concluído com sucesso! ===" << std::endl;
    return 0;
}