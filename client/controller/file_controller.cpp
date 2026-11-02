#include "client/controller/file_controller.hpp"

#include <cstdlib>
#include <iostream>

namespace kcftp {

void FileController::execute_command(const std::string& command, const std::string& argument) {
    // comandos locais
    if (command == "lls") {
        handle_lls();
    } else if (command == "lcd") {
        if (argument.empty()) {
            std::cout << "Usage: lcd <path>\n";
            return;
        }
        handle_lcd(argument);
    } else if (command == "clear") {
        handle_clear();
    }
    // Comandos remotos
    else if (command == "ls") {
        handle_ls();
    } else if (command == "cd") {
        if (argument.empty()) {
            std::cout << "Usage: cd <path>\n";
            return;
        }
        handle_cd(argument);
    } else if (command == "get") {
        if (argument.empty()) {
            std::cout << "Usage: get <filename>\n";
            return;
        }
        handle_get(argument);
    } else if (command == "put") {
        if (argument.empty()) {
            std::cout << "Usage: put <filename>\n";
            return;
        }
        handle_put(argument);
    } else {
        std::cout << "Unknown command: " << command << "\n";
    }
}

void FileController::handle_lls() {
    std::cout << "[LOCAL] Execting local directory listing...\n";
}

void FileController::handle_lcd(const std::string& path) {
    std::cout << "[LOCAL] Changing local directory to: " << path << "\n";
}

void FileController::handle_clear() {
    std::system("clear"); //ele injeta n terminal e limpa
}

void FileController::handle_ls() {
    std::cout << "[NETWORK] Requesting remote directory listing...\n";
}
void FileController::handle_cd(const std::string& path) {
    std::cout << "[NETWORK] Requesting remote director change to: " << path << "\n";
}

void FileController::handle_get(const std::string& filename) {
    std::cout << "[NETWORK] Requesting file download: " << filename<< "\n";
}

void FileController::handle_put(const std::string& filename) {
    std::cout << "[NETWORK] Requesting file upload: " << filename << "\n";
}

}  // namespace kcftp