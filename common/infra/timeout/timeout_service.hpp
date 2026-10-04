#include <cstdint>

namespace kcftp {

class TimeoutService{
    public:
        static constexpr uint16_t TIMEOUT_TIME = 30000; // 30 segundos de espera até timeout
        static constexpr uint8_t CHECK_DELAY = 100; // 1 checagem a cada 100 ms

        explicit TimeoutService();

        /**
        * @brief Checa se o tempo de timeout foi atingido
        *
        * Checa quantidade de tentativas com o delay do timeout com o máximo
        * de tempo permitido antes do timeout para calcular se
        * esse tempo limite de espera foi atingido
        *
        * @return Se o tempo de espera resultou em Timeout
        */
        bool checkTimeout();

        /**
        * @brief Reseta a quantidade de tentativas antes do timeout
        *
        * Seta a quantidade de tentativas como 0gi
        *
        */
        void resetTimeout();

    private:
        uint8_t times_tried;

};

}
