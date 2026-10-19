#include "common/infra/timeout/timeout_service.hpp"
#include "common/infra/codec/packet_codec.hpp"
#include "common/infra/socket/raw_socket.hpp"
#include "common/protocol/packet.hpp"
#include <cstddef>
#include <cstdint>
#include <sys/types.h>
#include "common/infra/network/stop_and_wait_sender.hpp"

namespace kcftp {

NetworkSendResponse StopAndWaitSender::sendAndWaitAck(const Packet& packet){

    // serializa o pacote e salve em packet_buf (atributo de StopAndWaitSender)
    size_t size = codec.serializePacket(packet, send_packet_buf, sizeof(send_packet_buf));

    // Checagem se o socket está aberto
    if (!socket.is_open()){
        return { NetworkSendStatus::SocketClosed, 0, "Network Socket is closed" };
    }

    // Retry do timeout caso necessário
    for(size_t i = 0; i < max_attempts; i++){

        // Envia o frame (pacote) usando o socket
        SocketSendResponse send = socket.sendFrame(send_packet_buf, size);
        if (send.status != SocketStatus::Ok || send.size != size){
            return { NetworkSendStatus::SocketError, 0, "Frame send failed or was incomplete" };
        }

        // Lógica de timeout de espera do pacote
        const uint32_t timeout_value = socket.getTimeoutMs() * (i + 1);
        TimeoutService timeout{std::chrono::milliseconds(timeout_value)};

        // loop para executar antes do pacote expirar
        while (!timeout.expired()) {
            // Espera o frame de volta e salva em packet_buf
            // Uso MAX_PACKET_SIZE porque é o tamanho padrão do buffer e o valor que sempre
            // queremos usar, porque o pacote nunca vai ser menor do que esse tamanho
            SocketRecvResponse recv = socket.recvFrame(
                recv_packet_buf, Packet::MAX_PACKET_SIZE, timeout.remainingMilliseconds());
            if (recv.status == SocketStatus::Error){
                return { NetworkSendStatus::SocketError, 0, "Socket receive failed" };
            } else if (recv.status == SocketStatus::Timeout){
                break; // Deu timeout, então precisa tentar novamente
            }

            try {
                Packet response_packet = codec.deserializePacket(recv_packet_buf, recv.size);
                if (response_packet.getSequence() != packet.getSequence()) continue;
                if (response_packet.getType() == PacketType::NACK) break;
                if (response_packet.getType() == PacketType::ERROR){
                    return { NetworkSendStatus::RemoteError, recv.size, "Remote reported ERROR" };
                }
                if (response_packet.getType() == PacketType::ACK){
                    return { NetworkSendStatus::Acknowledged, recv.size, "ACK received" };
                }
            } catch (const InvalidTypeException&) {
                continue; // Pacote de outro tipo não confirma; aguarda até o prazo desta tentativa.
            } catch (const InvalidCRCException&){
                // TODO: Logar mensagem de erro quando CRC der inválido
                continue; // só precisa enviar denovo para ele ter chance de aceitar
            } catch (const std::exception&) {
                continue; // Pacote inválido não confirma; aguarda até o prazo desta tentativa
            }
        }

    }

    // Se mesmo após esperar o máximo de tentativas não deu certo, retorna timeout
    return { NetworkSendStatus::Timeout, 0, "No ACK received before attempts were exhausted" };
}

// Construtor base
StopAndWaitSender::StopAndWaitSender(PacketCodec& codec_, RawSocket& socket_,
    uint8_t max_attempts_) : codec(codec_), socket(socket_), max_attempts(max_attempts_) {}

}
