#pragma once

#include <chrono>
#include <cstdint>

namespace kcftp {

class TimeoutService {
    public:
        // Cria um prazo absoluto; a medição usa relógio monotônico.
        explicit TimeoutService(std::chrono::milliseconds timeout);

        // Começa um prazo novo, para operações seguintes no mesmo objeto
        void restart(std::chrono::milliseconds timeout);

        // Informa se o prazo venceu.
        bool expired() const;

        // Milissegundos restantes, arredondados para cima; zero se expirado.
        std::uint32_t remainingMilliseconds() const;

    private:
        std::chrono::steady_clock::time_point deadline;
};

}
