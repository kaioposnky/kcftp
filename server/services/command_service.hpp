#pragma once

#include "common/protocol/packet.hpp"
#include "common/protocol/packet_factory.hpp"
#include "server/infra/file/file_manager_service.hpp"

#include <optional>
#include <string>

namespace kcftp {

struct CommandResult {
    Packet ack;                          // aceitação do pacote recebido
    std::optional<Packet> response;      // resultado do comando (OK/ERROR)
};

class CommandService {
    public:
        CommandService(FileManagerService& files, PacketFactory& factory);

        /**
        * @brief Envia ACK para dizer que pacote foi recebido e processa o pacote de comando
        *
        * Simula o para-e-espera, envia o ACK para informar recebimento,
        * depois retorna OK ou ERROR dependendo da resposta do processamento
        */
        CommandResult processPacket(const Packet& packet);

    private:

        PacketFactory& factory;
        FileManagerService& files;

        // Roteamento das ações por switch no tipo do pacote
        std::optional<Packet> dispatch(const Packet& packet);

        // Altera o diretório do estado da aplicação, faz validações
        // retorna OK se der para alterar o diretório e ERROR se tiver
        // qualquer problema de validação durante esse processamento
        std::optional<Packet> handleCd(const Packet& packet);

        // Gera o próximo número de sequência para um pacote (pedido + 1) mod 16
        static Sequence nextSequence(const Packet& request);

        // Retorna um pacote do tipo ERROR com uma mensagem atrelada (utilidade)
        Packet errorResponse(const Packet& request, const std::string& message);
};

}  // namespace kcftp
