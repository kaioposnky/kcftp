#pragma once

#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/protocol/packet_factory.hpp"
#include "common/infra/file/file_manager_service.hpp"
#include <optional>
#include <string>
#include <cstddef>

namespace kcftp {

class CommandService {
    public:
        CommandService(FileManagerService& files, PacketFactory& factory, StopAndWaitSender& sender, NetworkService& network);

        // CD devolve uma resposta; LS envia os pacotes e não devolve resposta extra
        std::optional<Packet> processPacket(const Packet& packet);

    private:
        FileManagerService& files;
        PacketFactory& factory;
        StopAndWaitSender& sender;
        NetworkService& network;

        std::optional<Packet> handleCd(const Packet& packet);
        std::optional<Packet> handleLS(const Packet& packet);
        std::optional<Packet> handleGET(const Packet& packet);
        /**
         * Divide o conteúdo em pacotes DATA e espera o ACK de cada um.
         * Conteúdo vazio envia um DATA de tamanho zero; não envia END.
         * content aponta para os bytes a enviar; size é a quantidade de bytes.
         *
         * sequence começa com a sequência do primeiro DATA e é atualizada
         * após cada ACK, ficando pronta para o próximo pacote.
         * Retorna true se todos os DATA forem confirmados; false se algum
         * envio não receber ACK, interrompendo o envio dos dados restantes.
         */
        bool sendData(const char* content, std::size_t size, Sequence& sequence);
        Packet errorResponse(const Packet& request, const std::string& message);
};

}  // namespace kcftp
