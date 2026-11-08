#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace kcftp {

class InvalidTypeException : public std::runtime_error {
    public:
        explicit InvalidTypeException(uint8_t type) :
            std::runtime_error("tipo de pacote inválido: " + std::to_string(type)) {}
};

}  // namespace kcftp
