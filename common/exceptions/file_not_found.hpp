#pragma once

#include <stdexcept>
#include <string>

namespace kcftp {

class FileNotFoundException : public std::runtime_error {
public:
    explicit FileNotFoundException(const std::string& file_path) : std::runtime_error("file not found: " + file_path) {}
};

} // namespace kcftp
