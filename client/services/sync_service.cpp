#include "client/services/sync_service.hpp"

namespace kcftp {

ClientSyncService::ClientSyncService(AppState& state, PacketFactory& factory)
    : state(state), factory(factory) {}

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
