#pragma once  // mesma coisa do
#include "common/models/states/app_state.hpp"
#include "common/protocol/packet.hpp"

namespace kcftp {

class PacketFactory {
   private:
    const AppState& state;

    // A função auxiliar fica escondida aqui! (Os valores padrão vão aqui)
    Packet basePacket(Sequence seq, PacketType type, Size size = 0, const Data& incoming_data = Data{});

   public:
    explicit PacketFactory(const AppState& state) : state(state) {}

    Packet criarACK(Sequence sequence);
    Packet criarNACK(Sequence sequence);
    Packet createSync(Sequence sequence);
    Packet createSyncResponse(Sequence sequence, SyncType status, const Address& destination);
    Packet criarDATA(Sequence sequence, Size size, const Data& incoming_data);
    Packet criarSTART_TRANSMISSION(Sequence sequence, Size size, const Data& incoming_data);
    Packet criarEND_TRANSMISSION(Sequence sequence);
    Packet criarLS(Sequence sequence);
    Packet criarGET(Sequence sequence, Size size, const Data& incoming_data);
    Packet criarPUT(Sequence sequence, Size size, const Data& incoming_data);
    Packet criarOK(Sequence sequence);
    Packet criarERROR(Sequence sequence, Size size, const Data& incoming_data);
    Packet criarCD(Sequence sequence, Size size, const Data& incoming_data);

};

} // namespace kcftp
