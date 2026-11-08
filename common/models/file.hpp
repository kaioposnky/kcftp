#pragma once

#include "common/exceptions/file_not_found.hpp"
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace kcftp {

class File {

    private:
        std::string path;
        std::size_t cached_size;
        std::size_t cached_last_modification;

        /**
        * @brief Inicializa o arquivo e cacheia metadados do arquivo
        *
        * @param file_path Caminho do arquivo
        */
        explicit File(std::string file_path)
            : path(std::move(file_path)) {
            // Inicializa os caches do arquivo, se existir
            if (std::filesystem::exists(path)){
                cached_size = std::filesystem::file_size(path);
                cached_last_modification = std::filesystem::last_write_time(path).time_since_epoch().count();
            } else {
                cached_size = 0;
                cached_last_modification = 0;
            }
        }
    public:

        /**
        * @brief Abre um arquivo existente e cacheia seus metadados
        *
        * Valida que o caminho existe e aponta para um arquivo regular.
        * Tamanho e data de modificação são cacheados na abertura
        *
        * @param file_path Caminho do arquivo a ser aberto
        * @return File com os metadados cacheados
        * @throws FileNotFoundException se o arquivo não existir
        * @throws std::runtime_error se o caminho não for um arquivo regular
        */
        static File open(const std::string& file_path) {
            if (!std::filesystem::exists(file_path)) {
                throw FileNotFoundException(file_path);
            }
            if (!std::filesystem::is_regular_file(file_path)) {
                throw std::runtime_error("file path is not a regular file: " + file_path);
            }
            return File(file_path);
        }

        /**
        * @brief Cria um arquivo (vazio)
        *
        * Cria os diretórios pais se necessário. Com "overwrite" falso não
        * sobrescreve um arquivo já existente
        *
        * @param file_path Caminho do arquivo a ser criado
        * @param overwrite Se true, sobrescreve um arquivo já existente
        * @return File do arquivo criado
        * @throws std::runtime_error se o arquivo já existir (sem overwrite) ou se
        * não for possível abrir o stream de saída
        */
        static File create(std::string& file_path, bool overwrite = false) {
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

            return File(file_path);
        }

        /**
        * @brief Retorna o caminho do arquivo
        *
        * @return Referência constante para o caminho
        */
        const std::string& get_path() const {
            return path;
        }

        /**
        * @brief Retorna o tamanho atual do arquivo em bytes
        *
        * Compara a data de modificação atual com a cacheada e só relê o tamanho
        * do disco se o arquivo mudou
        *
        * @return Tamanho do arquivo em bytes
        */
        std::size_t getSize() {
            // Atualiza o cached_size se o arquivo foi modificado, compara com informações do cache
            std::size_t last_modification = std::filesystem::last_write_time(path).time_since_epoch().count();
            if (cached_last_modification != last_modification) {
                cached_size = std::filesystem::file_size(path);
                cached_last_modification = last_modification;
            }
            return cached_size;
        }
};

}  // namespace kcftp
