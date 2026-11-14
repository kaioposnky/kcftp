#include "common/infra/file/file_manager_service.hpp"
#include "common/infra/file/file_repository.hpp"

#include "common/exceptions/file_not_found.hpp"
#include "common/models/states/app_state.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <utility>
#include <vector>

namespace kcftp {

FileManagerService::FileManagerService(AppState* state) : app_state(state) {}

void FileManagerService::initialize() {
    // home da variável de ambiente do OS (no linux é assim)
    const char* home = std::getenv("HOME");
    if (home == nullptr || *home == '\0') {
        throw std::runtime_error("HOME não está definido");
    }

    // Esse / no meio é do std::filesystem::path, funciona! (obrigado stackoverflow)
    const auto root = std::filesystem::path(home) / "kcftp";
    std::filesystem::create_directories(root);
    if (!std::filesystem::is_directory(root)) {
        throw std::runtime_error("A raiz de arquivos não é um diretório");
    }
    const auto canonical_root = std::filesystem::canonical(root).string();
    app_state->set_root_path(canonical_root);
    app_state->set_current_path(canonical_root);
}

const std::string& FileManagerService::get_current_path() const {
    return app_state->get_current_path();
}

const std::string& FileManagerService::get_root_path() const {
    return app_state->get_root_path();
}

// CD
void FileManagerService::set_current_path(std::string path) {
    if (path.empty() || path.find('\0') != std::string::npos || app_state->get_root_path().empty()) {
        throw std::invalid_argument("Caminho inválido ou serviço não inicializado");
    }

    const auto root = std::filesystem::canonical(app_state->get_root_path());
    const auto target = std::filesystem::canonical(std::filesystem::path(app_state->get_current_path()) / path);
    if (!std::filesystem::is_directory(target)) {
        throw std::runtime_error("O caminho não é um diretório");
    }

    auto root_part = root.begin();
    auto target_part = target.begin();
    for (; root_part != root.end() && target_part != target.end(); ++root_part, ++target_part) {
        if (*root_part != *target_part) throw std::runtime_error("Caminho fora da raiz permitida");
    }
    if (root_part != root.end()) throw std::runtime_error("Caminho fora da raiz permitida");
    app_state->set_current_path(target.string());
}

// LS
std::string FileManagerService::get_current_dir_files() const {
    std::vector<std::string> names;

    for (const auto& entry : std::filesystem::directory_iterator(get_current_path())) {
        names.push_back(entry.path().filename().string());
    }

    std::sort(names.begin(), names.end());

    std::string listing;
    for (const auto& name : names) {
        listing += name;
        listing += '\n';
    }
    return listing;
}
std::string FileManagerService::resolve_output_path(const std::string& path) const {
    if (path.empty() || path.find('\0') != std::string::npos || app_state->get_root_path().empty()) {
        throw std::invalid_argument("Caminho inválido ou serviço não inicializado");
    }

    const auto root = std::filesystem::canonical(app_state->get_root_path());
    // weakly_canonical não exige que o caminho exista, ao contrário do canonical
    const auto target = std::filesystem::weakly_canonical(std::filesystem::path(get_current_path()) / path);
    auto root_part = root.begin();
    auto target_part = target.begin();
    for (; root_part != root.end() && target_part != target.end(); ++root_part, ++target_part) {
        if (*root_part != *target_part) throw std::runtime_error("Caminho fora da raiz permitida");
    }
    if (root_part != root.end()) throw std::runtime_error("Caminho fora da raiz permitida");
    return target.string();
}

std::string FileManagerService::resolve_file_path(const std::string& path) const {
    const std::string resolved = resolve_output_path(path);
    if (!std::filesystem::is_regular_file(resolved)) throw std::runtime_error("O caminho não é um arquivo regular");
    return resolved;
}

void FileManagerService::create_file(const std::string& path) {
    FileRepository::create(path, true);
}


// GET
std::size_t FileManagerService::get_file_size(const std::string& path) const {
    auto file = FileRepository::open(path);
    return file.getSize();
}

std::vector<char> FileManagerService::read_file_batch(std::string path, std::size_t start, std::size_t end) {
    auto file = FileRepository::open(path);
    return file.read_bytes(start, end);
}

// PUT
bool FileManagerService::write_file_batch(std::string path, std::size_t start, std::vector<std::byte> content) {
    try {
        auto file = FileRepository::open(path);
        file.write_bytes(start, content);
        return true;
    } catch (const FileNotFoundException&) {
        // Arquivo novo: cria vazio e grava o bloco desde o inicio
        auto file = FileRepository::create(path);
        file.write_bytes(content);
        return false;
    }
}

}  // namespace kcftp
