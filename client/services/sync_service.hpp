#pragma once

#include "common/models/states/app_state.hpp"
#include "common/infra/network/network_service.hpp"
#include "common/protocol/packet_factory.hpp"

#include <optional>

namespace kcftp {

enum class SyncResult { Ignored, Accepted, Busy, Closed };
enum class SyncOperationResult { Completed, Timeout, SendError, ReceiveError, InvalidState };

const char* describeSyncOperationResult(SyncOperationResult result);

class ClientSyncService {
private:
    AppState& state;
    PacketFactory& factory;
    std::optional<Sequence> pending_request;
    std::optional<Sequence> pending_close;

    SyncOperationResult sendAndWait(NetworkService& network, const Packet& request,
                                    SyncResult expected, unsigned max_attempts);

public:
    explicit ClientSyncService(AppState& state, PacketFactory& factory);

    SyncOperationResult synchronize(NetworkService& network, Sequence sequence, unsigned max_attempts);
    SyncOperationResult finish(NetworkService& network, Sequence sequence, unsigned max_attempts);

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
