#pragma once

#include "common/infra/codec/packet_codec.hpp"
#include "common/infra/socket/raw_socket.hpp"
#include "common/protocol/packet.hpp"
#include <cstdint>
#include <string>


namespace kcftp {

// Resultado do envio do pacote
enum class NetworkSendStatus {
    Acknowledged, // Recebeu o ACK
    Timeout,      // Não teve resposta, Timeout
    SocketError,  // Deu erro ao enviar ou receber pelo socket
    ProtocolError,// A resposta recebida não era válida para o protocolo
    RemoteError,   // O socket remoto respondeu com ERROR
    SocketClosed
};

// Resposta de sendAndWaitAck().
struct NetworkSendResponse {
    NetworkSendStatus status; // Como terminou o envio.
    std::size_t size;         // Tamanho da resposta recebida; fica 0 se não veio resposta.
    std::string message;      // Mensagem explicando o resultado.
};

class StopAndWaitSender {
    public:
        // Envia o pacote e espera o ACK. Em NACK ou timeout, tenta de novo.
        NetworkSendResponse sendAndWaitAck(const Packet& packet);

        // max_attempts conta também o primeiro envio.
        StopAndWaitSender(PacketCodec& codec_, RawSocket& socket_, std::uint8_t max_attempts_);
    private:
        PacketCodec& codec; // Converte o pacote para bytes e a resposta para pacote.
        RawSocket& socket;  // Envia e recebe os frames.
        std::byte send_packet_buf[Packet::MAX_PACKET_SIZE]; // Guarda o pacote enviado para poder reenviar.
        std::byte recv_packet_buf[Packet::MAX_PACKET_SIZE]; // Guarda o frame recebido.
        std::uint8_t max_attempts; // Quantas vezes tenta enviar no total.
};

}
