#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>

namespace kcftp {

class File{

    private:
        std::string path;
        std::fstream stream;
        std::size_t cached_size;
        std::size_t cached_last_modification;

        /**
        * @brief Abre o stream binário de leitura e cacheia metadados do arquivo
        *
        * @param file_path Caminho do arquivo a ser aberto
        * @throws std::runtime_error se o stream não puder ser aberto
        */
        explicit File(std::string file_path)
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

        // Códigos de permissão para leitura e escrita
        static constexpr std::filesystem::perms READ_PERMISSION =
            std::filesystem::perms::owner_read | std::filesystem::perms::group_read |
            std::filesystem::perms::others_read;

        static constexpr std::filesystem::perms WRITE_PERMISSION =
            std::filesystem::perms::owner_write | std::filesystem::perms::group_write |
            std::filesystem::perms::others_write;

        /**
        * @brief Checa se o arquivo tem pelo menos uma das permissões pedidas
        *
        * @param permission Bits exigidos (ex: READ_PERMISSION)
        * @param action Nome da operação, usado na mensagem de erro
        * @throws std::runtime_error se nenhum dos bits estiver presente
        */
        void check_permission(std::filesystem::perms permission, const char* action) const {
            // Pega as informações do arquivo e verifica se tem um das permissões necessárias
            if ((std::filesystem::status(path).permissions() & permission) == std::filesystem::perms::none) {
                throw std::runtime_error("file is not " + std::string(action) + ": " + path);
            }
        }

        /**
        * @brief Exige permissão de leitura no arquivo
        * @throws std::runtime_error se o arquivo não for legível
        */
        void check_read_permission() const {
            check_permission(READ_PERMISSION, "readable");
        }

        /**
        * @brief Exige permissão de escrita no arquivo
        * @throws std::runtime_error se o arquivo não for gravável
        */
        void check_write_permission() const {
            check_permission(WRITE_PERMISSION, "writable");
        }


    public:

        /**
        * @brief Abre um arquivo existente para leitura
        *
        * Valida que o caminho existe e aponta para um arquivo regular antes de
        * abrir o stream. Tamanho e data de modificação são cacheados na abertura
        *
        * @param file_path Caminho do arquivo a ser aberto
        * @return File com o stream de leitura aberto
        * @throws std::runtime_error se o arquivo não existir, não for um arquivo
        * regular, ou falhar ao abrir o stream
        */
        static File open(std::string& file_path) {
            if (!std::filesystem::exists(file_path)) {
                throw std::runtime_error("file not found " + file_path);
            }
            if (!std::filesystem::is_regular_file(file_path)) {
                throw std::runtime_error("file path is not a regular file: " + file_path);
            }
            return File(file_path);
        }

        /**
        * @brief Cria um arquivo (vazio) e o abre para leitura
        *
        * Cria os diretórios pais se necessário. Com "overwrite" falso não
        * sobrescreve um arquivo já existente
        *
        * @param file_path Caminho do arquivo a ser criado
        * @param overwrite Se true, sobrescreve um arquivo já existente
        * @return File com o stream de leitura aberto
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
        * @brief Retorna o tamanho atual do arquivo em bytes
        *
        * Compara a data de modificação atual com a cacheada e só relê o tamanho
        * do disco se o arquivo mudou
        *
        * @return Tamanho do arquivo em bytes
        */
        std::size_t getSize(){
            // Atualiza o cached_size se o arquivo foi modificado, compara com informações do cache
            std::size_t last_modification = std::filesystem::last_write_time(path).time_since_epoch().count();
            if (cached_last_modification != last_modification) {
                cached_size = std::filesystem::file_size(path);
                cached_last_modification = last_modification;
            }
            return cached_size;
        }

        /**
        * @brief Lê o arquivo inteiro do início ao fim
        *
        * @return Bytes lidos (vetor de tamanho igual ao arquivo)
        */
        std::vector<char> read_bytes(){
            return read_bytes(0, getSize());
        }

        /**
        * @brief Lê um intervalo [start, end) de bytes do arquivo
        *
        * Se "end" ultrapassar o tamanho do arquivo, é truncado para o tamanho real
        *
        * @param start Offset inicial (base 0), inclusive
        * @param end Offset final, exclusivo
        * @return Bytes lidos, redimensionado para o total realmente lido
        * @throws std::runtime_error se start > end, se start > tamanho do arquivo,
        * ou se o stream não estiver aberto/posicionado
        */
        std::vector<char> read_bytes(std::size_t start, std::size_t end){

            // Checa se o arquivo está com permissão de leitura
            check_read_permission();

            // Validações para start e end do arquivo
            if (start > end){
                throw std::runtime_error("start must be less than or equal to end");
            }

            auto file_size = getSize();
            if (start > file_size){
                throw std::runtime_error("start must be less than or equal to file size");
            } else if (end > file_size){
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

        void write_bytes(std::vector<char>& content) {
            write_bytes(0, content);
        }

        void write_bytes(std::size_t start, std::vector<char>& content) {

            // Checa se o arquivo está com permissão de escrita
            check_write_permission();

            if (start > getSize()) {
                throw std::runtime_error("start must be less than or equal to file size");
            }

            // stream de escrita do arquivo iniciando na posição start
            stream.seekp(start);

            stream.write(content.data(), content.size());
            stream.flush(); // Limpa o buffer de escrita

            // Chama getSize para atualizar o cache
            // de tamanho e última modificação
            getSize();
        }

};

}  // namespace kcftp
