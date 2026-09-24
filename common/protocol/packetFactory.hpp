#pragma once  // mesma coisa do
#include "packet.hpp"

// declaracao da classe PacketFactory,onde cria e entrega o pacote pronto para ser enviado
class PacketFactory {
   public:
    kcftp::Packet criarACK(kcftp::Sequence sequence);   // demorei pra entender porque dava erro(usou o namespace)
    kcftp::Packet criarNACK(kcftp::Sequence sequence);  // usei a tipagem do namespace kcftp
    kcftp::Packet criarDATA(kcftp::Sequence sequence, kcftp::Size size, const std::byte* buffer);
};
