#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace kcftp {

// Sequence é uint8_t em packet.hpp; o tipo base evita include circular.
class InvalidSequenceException : public std::runtime_error {
    public:
        explicit InvalidSequenceException(uint8_t sequence) :
            std::runtime_error("sequência inválida: " + std::to_string(sequence) + " (máximo 15)") {}
};

}  // namespace kcftp
