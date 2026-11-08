#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace kcftp {

// CRC é uint32_t em packet.hpp; o tipo base evita include circular.
class InvalidCRCException : public std::runtime_error {
    public:
        explicit InvalidCRCException(uint32_t crc) :
            std::runtime_error("CRC inválido: " + std::to_string(crc)) {}
};

}  // namespace kcftp
