#include "client/controller/file_controller.hpp"

#include <algorithm>  // std::min
#include <cmath>
#include <cstddef>  // size_t
#include <cstdlib>
#include <filesystem>
#include <iostream>

#include "client/services/command_dispatcher.hpp"
#include "common/infra/file/file_manager_service.hpp"
#include "common/infra/transfer_progress.hpp"
#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/protocol/packet.hpp"

namespace kcftp {

namespace {
// Pacotes por chamada de download: equilibra escritas em disco e perda de progresso
constexpr std::size_t DOWNLOAD_CHUNK_PACKETS = 50;
// tamanho maximo lido do disco por vez no upload(aloco 5 mb e itero nele)
constexpr std::size_t UPLOAD_BLOCK_SIZE = 5 * 1024 * 1024;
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
    std::system("clear");  // ele injeta n terminal e limpa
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

    if (start_result.status == NetworkSendStatus::Timeout) {
        std::cerr << "Tentativa de iniciar download de arquivo remoto resultou em timeout.\n";
        return;
    } else if (start_result.status == NetworkSendStatus::RemoteError && start_result.message.empty()) {
        std::cerr << "Servidor retornou erro sem mensagem.\n";
        return;
    } else if (start_result.status != NetworkSendStatus::Started) {
        std::cerr << "Falha ao iniciar download de arquivo remoto: " << start_result.message << '\n';
        return;
    }

    try {
        files.create_file(file_path);
    } catch (const std::exception& error) {
        std::cerr << "Falha ao criar arquivo local: " << error.what() << '\n';
        return;
    }

    // Nesse ponto é garantido que enviamos get, recebemos start e demos ack
    const size_t file_size = start_result.file_size;
    Sequence last_sequence = start_result.last_sequence;
    PacketType last_packet_type = PacketType::START_TRANSMISSION;
    std::cout << start_result.message << '\n';

    // Variáveis para escrita do arquivo
    TransferProgress progress(file_size);
    size_t file_write_offset = 0;

    // Iniciar recepção dos dados do arquivo de fato
    constexpr size_t buffer_size = DOWNLOAD_CHUNK_PACKETS * Packet::DATA_MAX;
    std::vector<std::byte> buffer;  // buffer com tamanho do arquivo
    buffer.reserve(buffer_size);

    // Número de vezes para rodar o download de chunk de arquivos
    while (true) {
        // Faz as requisições e salva os dados do arquivo a ser baixado no buffer
        const auto data_result = dispatcher.downloadFileChunk(buffer, DOWNLOAD_CHUNK_PACKETS, last_sequence, last_packet_type);
        if (data_result.status == NetworkSendStatus::Timeout) {
            std::cerr << "Tentativa de download de arquivo remoto resultou em timeout.\n";
            return;
        }
        if (data_result.status == NetworkSendStatus::RemoteError && data_result.message.empty()) {
            std::cerr << "Servidor retornou erro sem mensagem.\n";
            return;
        }
        if (data_result.status != NetworkSendStatus::ChunkReceived &&
            data_result.status != NetworkSendStatus::Completed) {
            std::cerr << "Falha ao tentar fazer download de arquivo remoto: " << data_result.message << '\n';
            return;
        }
        last_sequence = data_result.last_sequence;
        // Escreve a parte do arquivo recebida pelo buffer no arquivo
        if (!buffer.empty()) {
            files.write_file_batch(file_path, file_write_offset, buffer);
            file_write_offset += buffer.size();  // Somar offset do que foi lido
            buffer.clear();                      // Limpar o buffer para novos dados
            progress.addTransferedBytesBatch(data_result.bytes_read, data_result.packets_read);
        }
        if (data_result.status == NetworkSendStatus::Completed) {
            break;
        }
    }

    if( file_size != file_write_offset){
        std::cerr << "Tamanho de arquivo retornado diferente do anunciado!\n";
        return;
    }

    std::cout << "Arquivo salvo com sucesso em " << file_path << "!" << '\n';
}

void FileController::handle_put(const std::string& filename) {
    // 1. Valida que o arquivo local existe, é regular e está dentro de ~/kcftp
    std::string local_path;
    std::size_t file_size = 0;
    try {
        local_path = files.resolve_file_path(filename);
        file_size = files.get_file_size(local_path);
    } catch (const std::exception& error) {
        std::cerr << "Arquivo local inválido: " << error.what() << '\n';
        return;
    }

    // Envia apenas o nome base do arquivo caso o usuário passe um subcaminho local
    const std::string remote_filename = std::filesystem::path(local_path).filename().string();

    // 2. Inicia o PUT (envia comando + START_TRANSMISSION com o tamanho e aguarda OK)
    const auto start_response = dispatcher.startFileUpload(remote_filename, file_size);
    if (start_response.status != NetworkSendStatus::Completed) {
        if (start_response.status == NetworkSendStatus::RemoteError && start_response.message.empty()) {
            std::cerr << "Servidor retornou erro sem mensagem.\n";
        } else {
            std::cerr << "Falha ao iniciar envio do arquivo: " << start_response.message << '\n';
        }
        return;
    }

    // 3. Lê o arquivo em blocos de até 5 MiB e envia fatiado em pacotes DATA
    // Se file_size == 0, pula direto para o END_TRANSMISSION
    TransferProgress progress(file_size);
    std::size_t offset = 0;
    while (offset < file_size) {
        const std::size_t batch_end = std::min<std::size_t>(file_size, offset + UPLOAD_BLOCK_SIZE);
        std::vector<char> block;
        try {
            block = files.read_file_batch(local_path, offset, batch_end);
        } catch (const std::exception& error) {
            std::cerr << "Falha ao ler arquivo local: " << error.what() << '\n';
            return;
        }

        if (block.empty()) {
            std::cerr << "Leitura inesperada de bloco vazio antes do fim do arquivo.\n";
            return;
        }

        const auto block_response = dispatcher.uploadFileBlock(block, progress);
        if (block_response.status != NetworkSendStatus::Acknowledged) {
            std::cerr << "Falha durante o envio do arquivo: " << block_response.message << '\n';
            return;
        }

        offset += block.size();
    }

    // 4. Encerra a transmissão e exige o ACK final do servidor
    const auto end_response = dispatcher.finishFileUpload();
    if (end_response.status != NetworkSendStatus::Acknowledged) {
        std::cerr << "Falha ao finalizar envio do arquivo: " << end_response.message << '\n';
        return;
    }

    std::cout << "Arquivo '" << remote_filename << "' enviado com sucesso (" << file_size << " bytes)!\n";
}

}  // namespace kcftp
