#pragma once  // mesma coisa do
#include "common/protocol/packet.hpp"

namespace kcftp {

// declaracao da classe PacketFactory,onde cria e entrega o pacote pronto para ser enviado
class PacketFactory {
   public:
    static Packet criarACK(Sequence sequence);   // demorei pra entender porque dava erro(usou o namespace)
    static Packet criarNACK(Sequence sequence);  // usei a tipagem do namespace kcftp
    static Packet criarDATA(Sequence sequence, Size size, const std::byte* buffer);
    static Packet basePacket(Sequence seq, PacketType type, Size size, Data incoming_data) {

};

}  // namespace kcftp
