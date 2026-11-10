#include "client/controller/file_controller.hpp"
#include "client/services/command_dispatcher.hpp"
#include "common/infra/file/file_manager_service.hpp"
#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/protocol/packet.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace kcftp {

namespace {
// Pacotes por chamada de download: equilibra escritas em disco e perda de progresso
constexpr std::size_t DOWNLOAD_CHUNK_PACKETS = 100;
}  // namespace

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
    // Valida o destino dentro da raiz local: rejeita ../ e nome vazio
    std::string file_path;
    try {
        file_path = files.resolve_output_path(filename);
    } catch (const std::exception& error) {
        std::cerr << "Nome de arquivo inválido: " << error.what() << '\n';
        return;
    }

    const auto start_result = dispatcher.startFileDownload(filename);

    if (start_result.status == NetworkSendStatus::Timeout){
        std::cerr << "Tentativa de iniciar download de arquivo remoto resultou em timeout.\n";
        return;
    } else if (start_result.status == NetworkSendStatus::RemoteError && start_result.message.empty()) {
        std::cerr << "Servidor retornou erro sem mensagem.\n";
        return;
    } else if (start_result.status != NetworkSendStatus::Started) {
        std::cerr << "Falha ao iniciar download de arquivo remoto: " << start_result.message << '\n';
        return;
    }

    // Nesse ponto é garantido que enviamos get, recebemos start e demos ack
    const size_t file_size = start_result.file_size;
    Sequence last_sequence = start_result.last_sequence;
    std::cout << start_result.message << '\n';

    // Variáveis para escrita do arquivo
    size_t file_write_offset = 0;

    // Iniciar recepção dos dados do arquivo de fato
    constexpr size_t buffer_size = DOWNLOAD_CHUNK_PACKETS * Packet::DATA_MAX;
    std::vector<std::byte> buffer; // buffer com tamanho do arquivo
    buffer.reserve(buffer_size);

    // Número de vezes para rodar o download de chunk de arquivos
    const size_t iterations = std::ceil(file_size / buffer_size);
    for(size_t i = 0; i < iterations; i ++){
        // Faz as requisições e salva os dados do arquivo a ser baixado no buffer
        const auto data_result = dispatcher.downloadFileChunk(buffer, DOWNLOAD_CHUNK_PACKETS, last_sequence);
        if (data_result.status == NetworkSendStatus::Timeout){
            std::cerr << "Tentativa de download de arquivo remoto resultou em timeout.\n";
            return;
        }
        if (data_result.status == NetworkSendStatus::RemoteError && data_result.message.empty()){
            std::cerr << "Servidor retornou erro sem mensagem.\n";
            return;
        }
        if (data_result.status != NetworkSendStatus::ChunkReceived &&
            data_result.status != NetworkSendStatus::Completed){
            std::cerr << "Falha ao tentar fazer download de arquivo remoto: " << data_result.message << '\n';
            return;
        }
        last_sequence = data_result.last_sequence;
        // Escreve a parte do arquivo recebida pelo buffer no arquivo
        if (!buffer.empty()){
            files.write_file_batch(file_path, file_write_offset, buffer);
            file_write_offset += buffer.size(); // Somar offset do que foi lido
            buffer.clear(); // Limpar o buffer para novos dados
        }
        if (data_result.status == NetworkSendStatus::Completed){
            break;
        }
    }

    std::cout << "Arquivo salvo com sucesso em " << file_path << "!" << '\n';
}

void FileController::handle_put(const std::string& filename) {
    std::cout << "[NETWORK] Requesting file upload: " << filename << "\n";
}

}  // namespace kcftp
