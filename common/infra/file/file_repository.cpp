#include "common/infra/file/file_repository.hpp"
#include "common/exceptions/file_not_found.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace kcftp {

// construtor por caminho do arquivo
FileRepository::FileRepository(std::string file_path)
    : path(std::move(file_path)) {

    const auto can_write = std::filesystem::status(path).permissions() & WRITE_PERMISSION;

    // Define o modo de abertura do stream com base nas permissões do arquivo
    if (can_write != std::filesystem::perms::none) {
        stream.open(path, std::ios::in | std::ios::out | std::ios::binary);
    } else {
        stream.open(path, std::ios::in | std::ios::binary);
    }

    if (!stream.is_open()) {
        throw std::runtime_error("failed to open stream: " + path);
    }

    cached_size = std::filesystem::file_size(path);
    cached_last_modification = std::filesystem::last_write_time(path).time_since_epoch().count();
}

// construtor pela classe do arquivo
FileRepository::FileRepository(const File& file)
    : FileRepository(file.get_path()) {}

void FileRepository::check_permission(std::filesystem::perms permission, const std::string& action) const {
    // Pega metadata do arquivo e verifica se tem uma das permissões necessárias
    if ((std::filesystem::status(path).permissions() & permission) == std::filesystem::perms::none) {
        throw std::runtime_error("file is not " + std::string(action) + ": " + path);
    }
}

void FileRepository::check_read_permission() const {
    check_permission(READ_PERMISSION, "readable");
}

void FileRepository::check_write_permission() const {
    check_permission(WRITE_PERMISSION, "writable");
}

FileRepository FileRepository::open(std::string& file_path) {
    if (!std::filesystem::exists(file_path)) {
        throw FileNotFoundException(file_path);
    }
    if (!std::filesystem::is_regular_file(file_path)) {
        throw std::runtime_error("file path is not a regular file: " + file_path);
    }
    return FileRepository(file_path);
}

FileRepository FileRepository::open(const std::string& file_path) {
    std::string p = file_path;
    return open(p);
}

FileRepository FileRepository::create(std::string& file_path, bool overwrite) {
    if (std::filesystem::exists(file_path) && !overwrite) {
        throw std::runtime_error("file already exists: " + file_path);
    }

    // Cria o diretório pai, se não existir.
    auto parent_path = std::filesystem::path(file_path).parent_path();
    if (!parent_path.empty()) {
        std::filesystem::create_directories(parent_path);
    }

    std::ofstream output_stream(file_path, std::ios::binary);
    if (!output_stream.is_open()) {
        throw std::runtime_error("failed to open output stream: " + file_path + " file is in use");
    }
    output_stream.close();

    return FileRepository(file_path);
}

FileRepository FileRepository::create(const std::string& file_path, bool overwrite) {
    std::string p = file_path;
    return create(p, overwrite);
}

std::size_t FileRepository::getSize() {
    // Atualiza o cached_size se o arquivo foi modificado, compara com informações do cache
    std::size_t last_modification = std::filesystem::last_write_time(path).time_since_epoch().count();
    if (cached_last_modification != last_modification) {
        cached_size = std::filesystem::file_size(path);
        cached_last_modification = last_modification;
    }
    return cached_size;
}

std::vector<char> FileRepository::read_bytes() {
    return read_bytes(0, getSize());
}

std::vector<char> FileRepository::read_bytes(std::size_t start, std::size_t end) {
    // Checa se o arquivo está com permissão de leitura
    check_read_permission();

    // Validações para start e end do arquivo
    if (start > end) {
        throw std::runtime_error("start must be less than or equal to end");
    }

    auto file_size = getSize();
    if (start > file_size) {
        throw std::runtime_error("start must be less than or equal to file size");
    } else if (end > file_size) {
        end = file_size;
    }

    // stream de leitura do arquivo
    if (!stream.is_open() || !stream) {
        throw std::runtime_error("Failed to open file: " + path);
    }
    stream.seekg(start, std::ios::beg);
    if (!stream.is_open() || !stream) {
        throw std::runtime_error("Failed to open file in position: "
            + std::to_string(start) + " - " + path);
    }

    auto content_size = end - start;

    // Vetor do conteúdo do arquivo
    std::vector<char> content(content_size);

    // Escreve o conteúdo do arquivo da posição start
    // com quantidade content_size (end-start) no
    // vetor de chars content
    stream.read(content.data(), content_size);

    // Redimensiona o vetor para o tamanho real lido
    // do arquivo para evitar dados indesejados
    content.resize(stream.gcount());

    return content;
}

void FileRepository::write_bytes(std::vector<std::byte>& content) {
    write_bytes(0, content);
}

void FileRepository::write_bytes(std::size_t start, std::vector<std::byte>& content) {
    // Checa se o arquivo está com permissão de escrita
    check_write_permission();

    if (start > getSize()) {
        throw std::runtime_error("start must be less than or equal to file size");
    }

    // stream de escrita do arquivo iniciando na posição start
    stream.seekp(start);

    stream.write(reinterpret_cast<const char*>(content.data()), static_cast<std::streamsize>(content.size()));
    stream.flush(); // Limpa o buffer de escrita

    // Chama getSize para atualizar o cache
    // de tamanho e última modificação
    getSize();
}

}  // namespace kcftp
