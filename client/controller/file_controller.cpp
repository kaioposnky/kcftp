#include "client/controller/file_controller.hpp"
#include "client/services/command_dispatcher.hpp"
#include "common/infra/file/file_manager_service.hpp"

#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace kcftp {

FileController::FileController(CommandDispatcher& dispatcher, FileManagerService& files)
    : dispatcher(dispatcher), files(files) {}

std::string FileController::getLocalPath() const {
    const auto relative = std::filesystem::path(files.get_current_path()).lexically_relative(files.get_root_path());
    return relative == "." ? "~/kcftp" : "~/kcftp/" + relative.string();
}

const std::string& FileController::getRemotePath() const {
    return remote_path;
}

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
    try {
        const auto listing = files.get_current_dir_files();
        if (listing.empty()) {
            std::cout << "Diretório local vazio.\n";
        } else {
            std::cout << listing;
        }
    } catch (const std::exception& error) {
        std::cerr << "Falha ao listar diretório local: " << error.what() << '\n';
    }
}

void FileController::handle_lcd(const std::string& path) {
    try {
        files.set_current_path(path);
    } catch (const std::exception& error) {
        std::cerr << "Falha ao alterar diretório local: " << error.what() << '\n';
    }
}

void FileController::handle_clear() {
    std::system("clear"); //ele injeta n terminal e limpa
}

void FileController::handle_ls() {
    const auto result = dispatcher.listDirectory();
    if (result.status == NetworkSendStatus::Completed) {
        if (result.content.empty()) {
            std::cout << "Diretório remoto vazio.\n";
        } else {
            std::cout << result.content;
        }
    } else if (result.status == NetworkSendStatus::RemoteError && result.message.empty()) {
        std::cerr << "Servidor retornou erro sem mensagem.\n";
    } else {
        std::cerr << "Falha ao listar diretório remoto: " << result.message << '\n';
    }
}

void FileController::handle_cd(const std::string& path) {
    const auto result = dispatcher.changeDirectory(path);
    if (result.status == NetworkSendStatus::Completed) {
        // O caminho remoto é uma representação do trajeto, não resolve links do servidor
        const std::filesystem::path argument(path);
        if (argument.is_absolute() || remote_path == "indisponível") {
            remote_path = "indisponível";
        } else {
            const auto relative = std::filesystem::path(remote_path == "~/kcftp" ? "" : remote_path.substr(8)) / argument;
            const auto normalized = relative.lexically_normal();
            remote_path = normalized.empty() || normalized == "." ? "~/kcftp" : "~/kcftp/" + normalized.string();
        }
        std::cout << "Diretório remoto alterado.\n";
    } else if (result.status == NetworkSendStatus::RemoteError && result.message.empty()) {
        std::cerr << "Servidor retornou erro sem mensagem.\n";
    } else {
        std::cerr << "Falha ao alterar diretório remoto: " << result.message << '\n';
    }
}

void FileController::handle_get(const std::string& filename) {
    std::cout << "[NETWORK] Requesting file download: " << filename<< "\n";
}

void FileController::handle_put(const std::string& filename) {
    std::cout << "[NETWORK] Requesting file upload: " << filename << "\n";
}

}  // namespace kcftp
