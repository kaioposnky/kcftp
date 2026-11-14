#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "common/infra/file/file_manager_service.hpp"
#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/protocol/packet_factory.hpp"

namespace kcftp {
class TransferProgress;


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

    std::optional<Packet> handlePUT(const Packet& packet);

    // Aguarda um pacote do cliente da sessão dentro da janela de retransmissão
    std::optional<Packet> waitClientPacket(const Address& client_mac);

    // Recebe DATA em sequência, deduplica retransmissões e grava em lotes no disco
    bool receivePutData(const std::string& file_path, const Address& client_mac,
                        Sequence start_sequence, std::size_t expected_size);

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
    bool sendData(const char* content, std::size_t size, Sequence& sequence, TransferProgress* progress = nullptr);
    Packet errorResponse(const Packet& request, const std::string& message);
};

}  // namespace kcftp
