#include "client/services/sync_service.hpp"
#include "common/infra/timeout/timeout_service.hpp"

#include <chrono>

namespace kcftp {

// Resultado da sincronização para ser informada no terminal
const char* describeSyncOperationResult(SyncOperationResult result) {
    switch (result) {
        case SyncOperationResult::Completed: return "Operação concluída.";
        case SyncOperationResult::Timeout: return "Tempo de espera esgotado.";
        case SyncOperationResult::SendError: return "Falha ao enviar sincronização.";
        case SyncOperationResult::ReceiveError: return "Falha ao receber resposta de sincronização.";
        case SyncOperationResult::InvalidState: return "Não foi possível iniciar a operação de sincronização.";
    }
    return "Resultado de sincronização desconhecido.";
}

ClientSyncService::ClientSyncService(AppState& state, PacketFactory& factory)
    : state(state), factory(factory) {}

SyncOperationResult ClientSyncService::sendAndWait(
    NetworkService& network, const Packet& request, SyncResult expected, unsigned max_attempts) {
    // Reenvia o mesmo pedido se não receber a resposta esperada dentro do prazo
    for (size_t i = 1; i <= max_attempts; ++i) {
        if (network.sendPacket(request) != PacketIoStatus::Ok) return SyncOperationResult::SendError;

        // Aumenta o tempo de espera a cada tentativa
        TimeoutService timeout{std::chrono::milliseconds(network.getTimeoutMs() * i)};
        while (!timeout.expired()) {
            const auto remaining = timeout.remainingMilliseconds();
            // Se o prazo já acabou, não inicia outra leitura
            if (remaining == 0) break;
            const auto received = network.receivePacket(remaining);
            if (received.status == PacketIoStatus::Timeout) break;
            if (received.status == PacketIoStatus::SocketError || received.status == PacketIoStatus::SocketClosed)
                return SyncOperationResult::ReceiveError;
            // Ignora pacotes inválidos e respostas inesperadas, incluindo BUSY
            if (received.status != PacketIoStatus::Ok || !received.packet) continue;
            if (processResponse(*received.packet) == expected) return SyncOperationResult::Completed;
        }
    }
    return SyncOperationResult::Timeout;
}

SyncOperationResult ClientSyncService::synchronize(NetworkService& network, Sequence sequence, unsigned max_attempts) {
    // Cria o sync, se não der para criar o sync retorna inválido
    const auto request = start(sequence);
    if (!request) return SyncOperationResult::InvalidState;
    return sendAndWait(network, *request, SyncResult::Accepted, max_attempts);
}

SyncOperationResult ClientSyncService::finish(NetworkService& network, Sequence sequence, unsigned max_attempts) {
    // Prepara um único pedido ser repetido se a confirmação der timeout
    const auto request = close(sequence);
    if (!request) return SyncOperationResult::InvalidState;
    // Só a confirmação do servidor da sessão encerra o estado local
    return sendAndWait(network, *request, SyncResult::Closed, max_attempts);
}

std::optional<Packet> ClientSyncService::start(Sequence sequence) {
    // Não inicia outra sessão enquanto estiver conectado ou encerrando
    if (state.is_session_active() || pending_close) return std::nullopt;
    Packet request = factory.createSync(sequence);
    // Guarda a sequência para conferir a resposta do servidor
    pending_request = sequence;
    return request;
}

std::optional<Packet> ClientSyncService::close(Sequence sequence) {
    // Só pede encerramento se tiver uma sessão ativa
    if (!state.is_session_active()) return std::nullopt;
    Packet request = factory.createSyncResponse(sequence, SyncType::CLOSE, state.get_remote_mac_address());
    // Guarda a sequência até receber a confirmação
    pending_close = sequence;
    return request;
}

SyncResult ClientSyncService::processResponse(const Packet& response) {
    // Validar resposta de sincronização destinada a este cliente
    if (response.getType() != PacketType::SYNC || response.getSize() != 1 ||
        response.getAddresses().receiver_address != state.get_local_mac_address()) {
        return SyncResult::Ignored;
    }

    const auto status = static_cast<SyncType>(response.getData()[0]);
    // Checa a resposta do sync
    if (pending_request && response.getSequence() == *pending_request && !state.is_session_active()) {
        // Se estiver ocupado, continua aguardando outro servidor
        if (status == SyncType::BUSY) return SyncResult::Busy;
        if (status == SyncType::ACCEPTED) {
            // guarda o servidor que aceitou e inicia a sessão
            state.start_session(response.getAddresses().sender_address);
            pending_request.reset();
            return SyncResult::Accepted;
        }
    }
    // Confirma o encerramento apenas com o servidor da sessão e a sequência esperada
    if (pending_close && response.getSequence() == *pending_close && status == SyncType::CLOSED &&
        state.is_session_active() && response.getAddresses().sender_address == state.get_remote_mac_address()) {
        state.end_session();
        pending_close.reset();
        return SyncResult::Closed;
    }
    return SyncResult::Ignored;
}

}  // namespace kcftp
