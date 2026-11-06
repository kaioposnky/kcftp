#pragma once

#include "common/protocol/packet.hpp"
#include "common/protocol/packet_factory.hpp"
#include "server/infra/file/file_manager_service.hpp"
#include "server/infra/file/file_repository.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace kcftp {

// Tipo de resposta multi-pacote que está sendo enviada (Listing entra com o LS)
enum class Stream { None, Listing, File };

class CommandService {
    public:
        CommandService(FileManagerService& files, PacketFactory& factory);

        // Processa o pacote e devolve o primeiro pacote da resposta.
        // GET/LS continuam no nextResponse(); CD já termina aqui.
        std::optional<Packet> processPacket(const Packet& packet);

        // Pega o próximo pacote do stream (DATA...END).
        // Nullopt quando acabou ou quando o comando não tem stream (CD).
        std::optional<Packet> nextResponse();

        // Descarta o stream em andamento (ACK não chegou) e fecha o arquivo
        void abortResponse();

    private:
        // Roteamento das ações por switch no tipo do pacote
        std::optional<Packet> dispatch(const Packet& packet);

        // Altera o diretório do estado da aplicação, faz validações
        // retorna OK se der para alterar o diretório e ERROR se tiver
        // qualquer problema de validação durante esse processamento
        std::optional<Packet> handleCd(const Packet& packet);

        // Escolhe o próximo pacote pelo stream aberto (hoje só File)
        std::optional<Packet> advanceStream();

        // START na primeira vez, DATA enquanto tiver byte, END quando acabar
        std::optional<Packet> nextFilePacket();

        // Erro no meio do stream: manda ERROR e limpa o estado
        Packet failStream(const std::string& message);

        // Pega a sequência atual e avança pra próxima, (n+1) % 16
        Sequence takeSequence();

        // Fecha o arquivo se tiver e zera o stream
        void resetStream();

        // Monta o START
        Packet startPacket(Sequence sequence);

        // Monta um DATA; conteúdo maior que 117 bytes estoura em vez de cortar
        Packet dataPacket(Sequence sequence, const std::vector<char>& content);

        // Monta o END
        Packet endPacket(Sequence sequence);

        // ERROR com sequência explícita, usado quando não tem pedido (meio do stream)
        Packet errorPacket(Sequence sequence, const std::string& message);

        // Retorna um pacote do tipo ERROR com uma mensagem atrelada (utilidade)
        Packet errorResponse(const Packet& request, const std::string& message);

        PacketFactory& factory;
        FileManagerService& files;

        Stream stream = Stream::None;
        bool stream_started = false;
        Sequence next_sequence = 0;
        std::optional<FileRepository> sending_file;
        std::size_t file_offset = 0;
};

}  // namespace kcftp
