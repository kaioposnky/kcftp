#include "common/infra/file/file_manager_service.hpp"
#include "common/infra/file/file_repository.hpp"

#include "common/exceptions/file_not_found.hpp"
#include "common/models/states/app_state.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace kcftp {

FileManagerService::FileManagerService(AppState* state) : app_state(state) {}

const std::string& FileManagerService::get_current_path() const {
    return app_state->get_current_path();
}

// CD
void FileManagerService::set_current_path(std::string path) {
    app_state->set_current_path(std::move(path));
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

// GET
std::vector<char> FileManagerService::read_file_batch(std::string path, std::size_t start, std::size_t end) {
    auto file = FileRepository::open(path);
    return file.read_bytes(start, end);
}

// PUT
bool FileManagerService::write_file_batch(std::string path, std::size_t start, std::vector<char> content) {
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
