#pragma once

#include <string>
#include <utility>

#include "client/controller/file_controller.hpp"

namespace kcftp {

class TerminalUserInterface {
   public:
    explicit TerminalUserInterface(FileController& controller);

    void run();

   private:
    FileController& controller;

    // ega a rimeira palavra como comando e preserva caminhos com espaços
    std::pair<std::string, std::string> parse_line(const std::string& line);
};

}  // namespace kcftp