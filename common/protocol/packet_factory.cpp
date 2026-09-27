
#include "common/protocol/packet.hpp"
#include "common/protocol/packet_factory.hpp"

namespace kcftp {

Packet PacketFactory::criarACK(Sequence sequence) {
    // preenche o preambulo cm zero
    Preamble preamble{};
    // declaro a struct ja passando o preambulo e o start mark, coisa de C++
    FrameSync frame_sync(preamble, FrameSync::START_MARK_VALUE);

    // mesma coisa para a struct Addresses
    Address empty_address = {0};
    Addresses addresses(empty_address, empty_address);

    // tamanho do pacote0 para ACK, pois não há dados
    // poderia passar zero direto, mas é mais legivel assim
    Size size = 0;

    // O tipo do pacote e ACK, fazendo assim para ficar mais legivel
    PacketType type = PacketType::ACK;

    // bffer de dados vazio, pois não há payload em um pacote ACK
    Data data{};

    // nao tem crc
    CRC crc = 0;

    // retornamos o pacote completo montado
    return Packet(frame_sync, addresses, size, sequence, type, data, crc);
}

Packet PacketFactory::criarNACK(Sequence sequence) {



    return Packet(frame_sync, addresses, size, sequence, type, data, crc);    
}

Packet PacketFactory::criarDATA(Sequence sequence, Size tamanho,
     const std::byte* buffer) {}

}  // namespace kcftp
