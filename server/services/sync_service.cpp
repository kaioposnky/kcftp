#include "server/services/sync_service.hpp"

namespace kcftp {

SyncService::SyncService(AppState& state, PacketFactory& factory) : state(state), factory(factory) {}

std::optional<Packet> SyncService::processRequest(const Packet& request) {
    // validar sincronização
    if (request.getType() != PacketType::SYNC || request.getSize() != 1 ||
        request.getData()[0] != static_cast<std::byte>(SyncType::REQUEST)) {
        return std::nullopt; // segundo o optional, retorna que não teve pacote
    }

    const Address& sender = request.getAddresses().sender_address;
    if (!state.is_session_active()) { //inicia sessão
        closed_client.reset();
        closed_sequence.reset();
        state.start_session(sender);
    }

    // Checa se o remoto é o que está sincronizado
    SyncType status = state.get_remote_mac_address() == sender ? SyncType::ACCEPTED : SyncType::BUSY;
    return factory.createSyncResponse(request.getSequence(), status, sender);
}

std::optional<Packet> SyncService::processClose(const Packet& request) {
    // validar fim de sincronização
    if (request.getType() != PacketType::SYNC || request.getSize() != 1 ||
        request.getData()[0] != static_cast<std::byte>(SyncType::CLOSE) ||
        request.getAddresses().receiver_address != state.get_local_mac_address()) {
        return std::nullopt;
    }

    const Address& sender = request.getAddresses().sender_address;
    // Só o cliente conectado pode encerrar a sessão
    if (state.is_session_active()) {
        if (sender != state.get_remote_mac_address()) return std::nullopt;
        Packet response = factory.createSyncResponse(request.getSequence(), SyncType::CLOSED, sender);
        closed_client = sender;
        closed_sequence = request.getSequence();
        // Libera a sessão depois de criar a confirmação
        state.end_session();
        return response;
    }
    // se a confirmação se perdeu, responde novamente ao mesmo pedido
    if (closed_client && closed_sequence && sender == *closed_client && request.getSequence() == *closed_sequence) {
        return factory.createSyncResponse(request.getSequence(), SyncType::CLOSED, sender);
    }
    // esse pedido nao tem sessão pendente
    return std::nullopt;
}

}  // namespace kcftp
