#pragma once

#include "common/models/states/app_state.hpp"
#include <cstddef>
#include <string>
#include <vector>

namespace kcftp {

class FileManagerService {

    private:
        AppState* app_state;

    public:
        explicit FileManagerService(AppState* state);

        // Cria ~/kcftp se necessário e define o diretório atual.
        // Lança exceção se HOME não estiver definido ou a pasta não puder ser criada.
        void initialize();

        /**
        * @brief Devolve o diretório atualmente em uso
        *
        * @return Referência para o caminho atual, sem copiar a string
        */
        const std::string& get_current_path() const;
        const std::string& get_root_path() const;

        /**
        * @brief Troca o diretório atual
        *
        * Resolve o caminho e só altera o estado se for um diretório dentro da raiz.
        * Lança exceção para caminho inválido, inexistente ou fora da raiz.
        *
        * @param path Novo diretório de trabalho
        */
        void set_current_path(std::string path);

        /**
        * @brief Monta a listagem do diretório atual
        *
        * Devolve o texto que o pacote LS envia de volta: um nome de entrada por
        * linha, em ordem alfabética, terminado por '\n'. Lista arquivos e
        * diretórios; o formato exato ainda está em aberto no protocolo, então
        * não há marcador para distinguir os dois nem caminho completo.
        *
        * @return Listagem pronta para ser fatiada em pacotes DATA
        * @throws std::filesystem::filesystem_error se o diretório não existir
        * ou não puder ser lido
        */
        std::string get_current_dir_files() const;

        // Resolve arquivo existente dentro da raiz a partir do diretório atual.
        std::string resolve_file_path(const std::string& path) const;

        // Resolve o caminho dentro da raiz a partir do diretório atual,
        // sem exigir que o arquivo exista (serve para destino de escrita).
        std::string resolve_output_path(const std::string& path) const;

        // Cria arquivo vazio ou substitui o conteúdo existente.
        void create_file(const std::string& path);

        // Retorna o tamanho em bytes de um arquivo existente.
        std::size_t get_file_size(const std::string& path) const;

        /**
        * @brief Lê um bloco do arquivo no intervalo [start, end)
        *
        * Usado na resposta a um GET: o arquivo vai em pedaços em vez de inteiro
        *
        * @param path  Caminho do arquivo a ser lido
        * @param start Offset inicial (base 0), inclusive
        * @param end   Offset final, exclusivo
        * @return Bytes lidos, no máximo (end - start)
        * @throws FileNotFoundException se o arquivo não existir
        * @throws std::runtime_error se start > end, start > tamanho do arquivo
        * ou o arquivo não tiver permissão de leitura
        */
        std::vector<char> read_file_batch(std::string path, std::size_t start, std::size_t end);

        /**
        * @brief Escreve um bloco do arquivo a partir de start
        *
        * Se o arquivo não existir, ele é criado e o bloco vai para o começo,
        * ignorando "start"
        *
        * @param path    Caminho do arquivo a ser escrito
        * @param start   Offset inicial (base 0) da escrita
        * @param content Bytes a serem gravados
        * @return true se o arquivo já existia, false se ele acabou de ser criado
        * @throws std::runtime_error se o arquivo não tiver permissão de escrita
        */
        bool write_file_batch(std::string path, std::size_t start, std::vector<std::byte> content);
};

}  // namespace kcftp
