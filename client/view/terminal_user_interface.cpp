#include "client/view/terminal_user_interface.hpp"

#include <iostream>

namespace kcftp {

TerminalUserInterface::TerminalUserInterface(FileController& ctrl)
    : controller(ctrl) {}

void TerminalUserInterface::run() {
    std::string line;

    std::cout << "Cmds: lls, lcd, ls, cd, get, put, clear, exit\n\n";

    // Loop principal do terminal
    while (true) {
        std::cout << "L: " << controller.getLocalPath() << " R: " << controller.getRemotePath() << " > ";
        // le a linha de comando do usuário
        if (!std::getline(std::cin, line)) break;

        // ignora linhas vazias
        if (line.empty()) continue;

        // separa a linha em comando e argumento
        auto [command, argument] = parse_line(line);

        // sai d lpp
        if (command == "exit" || command == "quit") {
            break;
        }

        controller.execute_command(command, argument);
    }
}

std::pair<std::string, std::string> TerminalUserInterface::parse_line(const std::string& line) {
    size_t first_space = line.find_first_of(" \t");

    if (first_space == std::string::npos) {
        return {line, ""};
    }

    std::string command = line.substr(0, first_space);

    size_t arg_start = line.find_first_not_of(" \t", first_space);
    std::string argument = (arg_start != std::string::npos) ? line.substr(arg_start) : "";

    return {command, argument};
}

}  // namespace kcftp
