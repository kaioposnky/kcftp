#include "server/services/sync_service.hpp"
#include "common/protocol/packet.hpp"

namespace kcftp {

SyncService::SyncService(AppState& state, PacketFactory& factory) : state(state), factory(factory) {}


std::optional<Packet> SyncService::processPacket(const Packet& packet){

    // validar processamento de pacote
    if (packet.getType() != PacketType::SYNC || packet.getSize() != 1) {
        return std::nullopt; // segundo o optional, retorna que não teve pacote
    }

    switch (static_cast<SyncType>(packet.getData()[0])) {
        // conectar sessão do protocolo
        case SyncType::REQUEST:
            if (packet.getAddresses().receiver_address != BROADCAST_ADDRESS) {
                return std::nullopt;
            }
            return processRequest(packet);

        // fechar sessão do protocolo
        case SyncType::CLOSE:
            if (packet.getAddresses().receiver_address != state.get_local_mac_address()) {
                return std::nullopt;
            }
            return processClose(packet);

        // nenhuma dessas, ignorar
        default:
            return std::nullopt;
    }
}

std::optional<Packet> SyncService::processRequest(const Packet& request) {

    const Address& sender = request.getAddresses().sender_address;
    if (!state.is_session_active()) { //inicia sessão
        closed_client.reset();
        closed_sequence.reset();
        // Cada sessão começa na raiz, sem alterar o diretório em retransmissões
        state.set_current_path(state.get_root_path());
        state.start_session(sender);
    }

    // Checa se o remoto é o que está sincronizado
    SyncType status = state.get_remote_mac_address() == sender ? SyncType::ACCEPTED : SyncType::BUSY;
    return factory.createSyncResponse(request.getSequence(), status, sender);
}

std::optional<Packet> SyncService::processClose(const Packet& request) {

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
