#pragma once

#include "common/models/file.hpp"
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace kcftp {

class FileRepository {

    private:
        std::string path;
        std::fstream stream;
        std::size_t cached_size;
        std::size_t cached_last_modification;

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
        void check_permission(std::filesystem::perms permission, const std::string& action) const;

        /**
        * @brief Exige permissão de leitura no arquivo
        * @throws std::runtime_error se o arquivo não for legível
        */
        void check_read_permission() const;

        /**
        * @brief Exige permissão de escrita no arquivo
        * @throws std::runtime_error se o arquivo não for gravável
        */
        void check_write_permission() const;

        /**
        * @brief Abre o stream binário de leitura e cacheia metadados do arquivo
        *
        * @param file_path Caminho do arquivo a ser aberto
        * @throws std::runtime_error se o stream não puder ser aberto
        */
        explicit FileRepository(std::string file_path);

        /**
        * @brief Inicializa o repositório a partir de um File model
        *
        * @param file Objeto File com metadados do arquivo
        */
        explicit FileRepository(const File& file);

    public:
        /**
        * @brief Abre um arquivo existente para leitura
        *
        * Valida que o caminho existe e aponta para um arquivo regular antes de
        * abrir o stream. Tamanho e data de modificação são cacheados na abertura
        *
        * @param file_path Caminho do arquivo a ser aberto
        * @return FileRepository com o stream de leitura aberto
        * @throws std::runtime_error se o arquivo não existir, não for um arquivo
        * regular, ou falhar ao abrir o stream
        */
        static FileRepository open(std::string& file_path);
        static FileRepository open(const std::string& file_path);

        /**
        * @brief Cria um arquivo (vazio) e o abre para leitura
        *
        * Cria os diretórios pais se necessário. Com "overwrite" falso não
        * sobrescreve um arquivo já existente
        *
        * @param file_path Caminho do arquivo a ser criado
        * @param overwrite Se true, sobrescreve um arquivo já existente
        * @return FileRepository com o stream de leitura aberto
        * @throws std::runtime_error se o arquivo já existir (sem overwrite) ou se
        * não for possível abrir o stream de saída
        */
        static FileRepository create(std::string& file_path, bool overwrite = false);
        static FileRepository create(const std::string& file_path, bool overwrite = false);

        /**
        * @brief Retorna o caminho atual do arquivo
        *
        * @return Referência constante para o caminho
        */
        const std::string& get_path() const;

        /**
        * @brief Retorna o tamanho atual do arquivo em bytes
        *
        * Compara a data de modificação atual com a cacheada e só relê o tamanho
        * do disco se o arquivo mudou
        *
        * @return Tamanho do arquivo em bytes
        */
        std::size_t getSize();

        /**
        * @brief Lê o arquivo inteiro do início ao fim
        *
        * @return Bytes lidos (vetor de tamanho igual ao arquivo)
        */
        std::vector<char> read_bytes();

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
        std::vector<char> read_bytes(std::size_t start, std::size_t end);

        /**
        * @brief Escreve os bytes do conteúdo no início do arquivo
        *
        * @param content Bytes a serem gravados
        * @throws std::runtime_error se o arquivo não tiver permissão de escrita
        */
        void write_bytes(std::vector<std::byte>& content);

        /**
        * @brief Escreve os bytes do conteúdo a partir de uma posição no arquivo
        *
        * @param start Offset inicial (base 0) da escrita
        * @param content Bytes a serem gravados
        * @throws std::runtime_error se start > tamanho do arquivo ou se o arquivo
        * não tiver permissão de escrita
        */
        void write_bytes(std::size_t start, std::vector<std::byte>& content);
};

}  // namespace kcftp
