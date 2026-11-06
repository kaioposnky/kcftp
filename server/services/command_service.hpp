#pragma once

#include "common/protocol/packet.hpp"
#include "common/protocol/packet_factory.hpp"
#include "server/infra/file/file_manager_service.hpp"

#include <optional>
#include <string>

namespace kcftp {

class CommandService {
    public:
        CommandService(FileManagerService& files, PacketFactory& factory);

        /**
        * @brief Processa o pacote de comando e devolve a resposta
        *
        * Retorna OK quando a ação foi executada e ERROR quando o processamento
        * falhou. NACK é da camada de transmissão, não é gerado aqui.
        */
        std::optional<Packet> processPacket(const Packet& packet);

    private:

        PacketFactory& factory;
        FileManagerService& files;

        // Roteamento das ações por switch no tipo do pacote
        std::optional<Packet> dispatch(const Packet& packet);

        // Altera o diretório do estado da aplicação, faz validações
        // retorna OK se der para alterar o diretório e ERROR se tiver
        // qualquer problema de validação durante esse processamento
        std::optional<Packet> handleCd(const Packet& packet);

        // Retorna um pacote do tipo ERROR com uma mensagem atrelada (utilidade)
        Packet errorResponse(const Packet& request, const std::string& message);
};

}  // namespace kcftp
