
#include "common/protocol/packet.hpp"
#include "common/protocol/packet_factory.hpp"

namespace kcftp {

Packet PacketFactory::criarACK(Sequence sequence) {

    // inicia a struct Addresses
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
    return Packet(addresses, size, sequence, type, data, crc);
}

Packet PacketFactory::criarNACK(Sequence sequence) {

    throw std::runtime_error("not implemented");

    // return Packet(addresses, size, sequence, type, data);
}

Packet PacketFactory::criarDATA(Sequence sequence, Size tamanho, const std::byte* buffer) {

    throw std::runtime_error("not implemented");

}

}  // namespace kcftp
