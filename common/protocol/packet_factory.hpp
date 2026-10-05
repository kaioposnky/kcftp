#pragma once  // mesma coisa do
#include "common/protocol/packet.hpp"

namespace kcftp {

class PacketFactory {
   private:
    // A função auxiliar fica escondida aqui! (Os valores padrão vão aqui)
    static Packet basePacket(Sequence seq, PacketType type, Size size = 0, const Data& incoming_data = Data{});

   public:
    static Packet criarACK(Sequence sequence);
    static Packet criarNACK(Sequence sequence);
    static Packet criarDATA(Sequence sequence, Size size, const Data& incoming_data);
    static Packet criarLS(Sequence sequence, Size size, const Data& incoming_data);
    static Packet criarGET(Sequence sequence, Size size, const Data& incoming_data);
    static Packet criarPUT(Sequence sequence, Size size, const Data& incoming_data);
};

} // namespace kcftp