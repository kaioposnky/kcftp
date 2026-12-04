#include "common/infra/timeout/timeout_service.hpp"
#include "common/protocol/packet.hpp"
#include <cstddef>
#include <cstdint>
#include <sys/types.h>
#include "common/infra/network/stop_and_wait_sender.hpp"

namespace kcftp {

NetworkSendResponse StopAndWaitSender::sendAndWaitResponse(const Packet& packet){

    // Checagem se o socket está aberto
    if (!network.isOpen()){
        return { NetworkSendStatus::SocketClosed, 0, "Network Socket is closed" };
    }

    // Retry do timeout caso necessário
    for(size_t i = 0; i < max_attempts; i++){

        // Envia o frame (pacote) usando o socket
        const auto send = network.sendPacket(packet);
        // Timeout no envio costuma ser a interface momentaneamente fora do ar
        // (cabo desconectado). Não aborta: tenta de novo até esgotar as tentativas.
        if (send == PacketIoStatus::Timeout){
            continue;
        }
        if (send != PacketIoStatus::Ok){
            return { NetworkSendStatus::SocketError, 0, "Frame send failed or was incomplete" };
        }

        // Lógica de timeout de espera do pacote
        const uint32_t timeout_value = network.getTimeoutMs() * (i + 1);
        TimeoutService timeout{std::chrono::milliseconds(timeout_value)};

        // loop para executar antes do pacote expirar
        while (!timeout.expired()) {
            const auto recv = network.receivePacket(timeout.remainingMilliseconds());
            if (recv.status == PacketIoStatus::SocketError || recv.status == PacketIoStatus::SocketClosed){
                return { NetworkSendStatus::SocketError, 0, "Socket receive failed" };
            } else if (recv.status == PacketIoStatus::Timeout){
                break; // Deu timeout, então precisa tentar novamente
            } else if (recv.status != PacketIoStatus::Ok){
                continue; // Pacote inválido, aguarda até o timeout chegar
            }

            const Packet& response_packet = *recv.packet;
            // A resposta deve vir do destinatário e ter a sequência do pedido
            const auto& sent_addresses = packet.getAddresses();
            if (!response_packet.matchesExpected(sent_addresses.receiver_address,
                                                 sent_addresses.sender_address,
                                                 packet.getSequence())) continue;
            // LS começa com DATA, sem START separado
            if (packet.getType() == PacketType::LS && response_packet.getType() == PacketType::DATA) {
                return { NetworkSendStatus::Started, recv.size, "DATA received", response_packet };
            }
            // START exige OK; END exige ACK, não outra resposta de sucesso.
            if (packet.getType() == PacketType::START_TRANSMISSION && response_packet.getType() == PacketType::ACK) continue;
            if (packet.getType() == PacketType::END_TRANSMISSION && response_packet.getType() == PacketType::OK) continue;
            if (response_packet.getType() == PacketType::NACK) break;
            if (response_packet.getType() == PacketType::ERROR){
                // Usa apenas os bytes válidos de Data, sem incluir o padding
                const auto& data = response_packet.getData();
                return { NetworkSendStatus::RemoteError, recv.size,
                         std::string(reinterpret_cast<const char*>(data.data()), response_packet.getSize()) };
            }
            // comando não tem ACK, o OK com a mesma sequência já serve de confirmação
            if (response_packet.getType() == PacketType::OK){
                return { NetworkSendStatus::Completed, recv.size, "OK received" };
            }
            if (response_packet.getType() == PacketType::ACK){
                return { NetworkSendStatus::Acknowledged, recv.size, "ACK received" };
            }
        }

    }

    // Se mesmo após esperar o máximo de tentativas não deu certo, retorna timeout
    return { NetworkSendStatus::Timeout, 0, "No ACK received before attempts were exhausted" };
}

// Construtor base
StopAndWaitSender::StopAndWaitSender(NetworkService& network_, uint8_t max_attempts_)
    : network(network_), max_attempts(max_attempts_) {}

}
