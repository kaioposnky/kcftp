
#include <cstring>

#include "common/protocol/packet_factory.hpp"

#include "common/protocol/packet.hpp"
#include "packet.hpp"
#include "packet_factory.hpp"

namespace kcftp {

Packet PacketFactory::criarACK(Sequence sequence) {

    // retornamos o pacote completo montado
    return basePacket(sequence, PacketType::ACK);
}

Packet PacketFactory::criarNACK(Sequence sequence) {

    // retornamos o pacote completo montado
    // return Packet(addresses, size, sequence, type, data);
    return basePacket(sequence, PacketType::NACK);
}

Packet PacketFactory::criarDATA(Sequence sequence, Size size, const std::array<char>& incoming_data) {

    Packet basePacket = basePacket(sequence, PacketType::DATA, size);

    Data data = incoming_data;

    // return Packet(addresses, size, sequence, type, data);
    return basePacket;
}

Packet PacketFactory::criarLS(Sequence sequence, Size size, const std::array<char>& incoming_data) {

    Packet basePacket = basePacket(sequence, PacketType::DATA, size);

    Data data = incoming_data;

    // return Packet(addresses, size, sequence, type, data);
    return basePacket;
}

Packet PacketFactory::criarGET(Sequence sequence, Size size, const std::array<char>& incoming_data) {

    Packet basePacket = basePacket(sequence, PacketType::DATA, size);

    Data data = incoming_data;

    // return Packet(addresses, size, sequence, type, data);
    return basePacket;
}

Packet PacketFactory::criarPUT(Sequence sequence, Size size, const std::array<char>& incoming_data) {

    Packet basePacket = basePacket(sequence, PacketType::DATA, size);

    Data data = incoming_data;

    // return Packet(addresses, size, sequence, type, data);
    return basePacket;
}

Packet PacketFactory::criarPUT(Sequence sequence, Size size, const std::array<char>& incoming_data) {
    Packet base = basePacket(sequence, PacketType::PUT);
    base = basePacket(sequence, PacketType::PUT, 4);
     base = basePacket(sequence, PacketType::PUT, size, incoming_data);
    return basePacket(sequence, PacketType::PUT, size, incoming_data);
}


Packet PacketFactory::basePacket(Sequence seq, PacketType type, Size size = 0, Data incoming_data = Data{}) {
    // inicia a struct Addresses
    Address empty_address = {0};
    Addresses addresses(empty_address, empty_address);

    // bffer de dados vazio, pois não há payload em um pacote ACK
    Data data = incoming_data;

    return Packet(addresses, size, seq, type, data);
}

}  // namespace kcftp
