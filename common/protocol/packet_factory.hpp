#pragma once  // mesma coisa do
#include "common/protocol/packet.hpp"

namespace kcftp {

// declaracao da classe PacketFactory,onde cria e entrega o pacote pronto para ser enviado
class PacketFactory {
   public:
    Packet criarACK(Sequence sequence);   // demorei pra entender porque dava erro(usou o namespace)
    Packet criarNACK(Sequence sequence);  // usei a tipagem do namespace kcftp
    Packet criarDATA(Sequence sequence, Size size, const std::byte* buffer);
};

}  // namespace kcftp
