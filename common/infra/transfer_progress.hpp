#pragma once

#include <cstddef>
#include <iomanip>
#include <iostream>

namespace kcftp {

class TransferProgress {
   public:
    explicit TransferProgress(std::size_t total) : total(total) {}

    // Adiciona a quantidade de bytes transferidos num pacote
    void addTransferedBytes(std::size_t bytes) {
        transferred += bytes;
        packets++;
        if (packets == PACKETS_PER_PRINT || transferred == total) {
            showTransferStatus();
            packets = 0;
        }
    }

    // Adiciona vários bytes transferidos por pacotes
    void addTransferedBytesBatch(std::size_t bytes, std::size_t packet_count) {
        transferred += bytes;
        packets += packet_count;
        if (packets >= PACKETS_PER_PRINT || transferred == total) {
            showTransferStatus();
            packets %= PACKETS_PER_PRINT;
        }
    }

   private:
    static constexpr std::size_t PACKETS_PER_PRINT = 1000;

    // Mostra o status de transferência
    void showTransferStatus() const {
        if (total == 0) return; // isso as vezes dava division by zero error
        const double percentage = 100.0 * transferred / total;
        // guarda as flags do cout antes de mudar as casas decimais
        const auto default_flags = std::cout.flags();
        const auto default_precision = std::cout.precision();
        std::cout << transferred << "/" << total << " bytes transferidos! ("
                  << std::fixed << std::setprecision(1) << percentage << "%)" << '\n';
        // volta a formatação anterior para não afetar os próximos prints
        std::cout.flags(default_flags);
        std::cout.precision(default_precision);
    }

    std::size_t total;
    std::size_t transferred = 0;
    std::size_t packets = 0;
};

}  // namespace kcftp
