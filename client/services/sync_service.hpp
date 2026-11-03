#pragma once

#include "common/models/states/app_state.hpp"
#include "common/protocol/packet_factory.hpp"

#include <optional>

namespace kcftp {

enum class SyncResult { Ignored, Accepted, Busy, Closed };

class ClientSyncService {
private:
    AppState& state;
    PacketFactory& factory;
    std::optional<Sequence> pending_request;
    std::optional<Sequence> pending_close;

public:
    explicit ClientSyncService(AppState& state, PacketFactory& factory);

    // Cria o pedido em broadcast e guarda a sequência para conferir a resposta
    // Não inicia outra descoberta enquanto houver uma sessão ativa ou encerramento pendente
    std::optional<Packet> start(Sequence sequence);

    // Cria o pedido de encerramento para o servidor da sessão
    // A sessão só é apagada quando a confirmação correspondente chega
    std::optional<Packet> close(Sequence sequence);

    // Aceita respostas destinadas ao cliente com a sequência esperada
    // BUSY mantém a descoberta pendente para permitir resposta de outro servidor
    // Respostas inesperadas são ignoradas sem mudar a sessão
    SyncResult processResponse(const Packet& response);
};

}  // namespace kcftp
