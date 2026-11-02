#include "common/protocol/packet_factory.hpp"

// Removemos os includes duplicados para deixar tudo limpo!

namespace kcftp {

Packet PacketFactory::basePacket(Sequence seq, PacketType type, Size size, const Data& incoming_data) {
    Address empty_address = {0};
    Addresses addresses(empty_address, empty_address);
    CRC crc = 0;  // vai ser calulado no construtor do Packet
    return Packet(addresses, size, seq, type, incoming_data, crc);
}

Packet PacketFactory::criarACK(Sequence sequence) {
    // carrega um Data{} vazio porque não há payload
    return basePacket(sequence, PacketType::ACK, 0, Data{});
}

Packet PacketFactory::criarNACK(Sequence sequence) {
    return basePacket(sequence, PacketType::NACK, 0, Data{}); //mesma coisa do ack, muda o tipo
}


//daqui em diante entra um data, se tirar o const ele buga
Packet PacketFactory::criarDATA(Sequence sequence, Size size, const Data& incoming_data) {
    return basePacket(sequence, PacketType::DATA, size, incoming_data);
}

Packet PacketFactory::criarLS(Sequence sequence, Size size, const Data& incoming_data) {
    // segundo o kaio eu posso fazer isso
    return basePacket(sequence, PacketType::LS, size, incoming_data);
}

Packet PacketFactory::criarGET(Sequence sequence, Size size, const Data& incoming_data) {
    return basePacket(sequence, PacketType::GET, size, incoming_data);
}

Packet PacketFactory::criarPUT(Sequence sequence, Size size, const Data& incoming_data) {
    return basePacket(sequence, PacketType::PUT, size, incoming_data);
}

}  // namespace kcftp