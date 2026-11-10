#pragma once

#include "common/infra/network/network_service.hpp"
#include "common/protocol/packet.hpp"
#include <cstdint>
#include <optional>
#include <string>


namespace kcftp {

// Resultado do envio do pacote
enum class NetworkSendStatus {
    Acknowledged, // Recebeu o ACK
    Started,      // Recebeu o primeiro DATA do LS
    Completed,    // Recebeu OK, comando não tem ACK
    Timeout,      // Não teve resposta, Timeout
    SocketError,  // Deu erro ao enviar ou receber pelo socket
    ProtocolError,// A resposta recebida não era válida para o protocolo
    RemoteError,   // O socket remoto respondeu com ERROR
    SocketClosed, // O socket estava fechado
    ChunkReceived // Chunk de dados recebido
};

// Resposta de sendAndWaitAck().
struct NetworkSendResponse {
    NetworkSendStatus status; // Como terminou o envio.
    std::size_t size;         // Tamanho da resposta recebida; fica 0 se não veio resposta.
    std::string message;      // Mensagem explicando o resultado.
    std::optional<Packet> packet = std::nullopt; // Primeiro DATA do LS, quando houver
};

class StopAndWaitSender {
    public:
        // Envia o pacote e espera o ACK. Em NACK ou timeout, tenta de novo.
        NetworkSendResponse sendAndWaitResponse(const Packet& packet);

        // max_attempts conta também o primeiro envio.
        StopAndWaitSender(NetworkService& network, std::uint8_t max_attempts_);
    private:
        NetworkService& network; // Envia e recebe pacotes pelo transporte comum.
        std::uint8_t max_attempts; // Quantas vezes tenta enviar no total.
};

}
