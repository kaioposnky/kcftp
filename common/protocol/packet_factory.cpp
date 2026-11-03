#include "common/protocol/packet_factory.hpp"

// Removemos os includes duplicados para deixar tudo limpo!

namespace kcftp {

Packet PacketFactory::basePacket(Sequence seq, PacketType type, Size size, const Data& incoming_data) {
    Addresses addresses(state.get_remote_mac_address(), state.get_local_mac_address());
    // CRC vai ser calculado no construtor do Packet
    return Packet(addresses, size, seq, type, incoming_data);
}

Packet PacketFactory::criarACK(Sequence sequence) {
    // carrega um Data{} vazio porque não há payload
    return basePacket(sequence, PacketType::ACK, 0, Data{});
}

Packet PacketFactory::criarNACK(Sequence sequence) {
    return basePacket(sequence, PacketType::NACK, 0, Data{}); //mesma coisa do ack, muda o tipo
}

Packet PacketFactory::createSync(Sequence sequence) {
    Address broadcast = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff}; // sync usa endereço de broadcast
    Addresses addresses(broadcast, state.get_local_mac_address());
    Data data{};
    data[0] = static_cast<std::byte>(SyncType::REQUEST);
    return Packet(addresses, 1, sequence, PacketType::SYNC, data);
}

Packet PacketFactory::createSyncResponse(Sequence sequence, SyncType status, const Address& destination) {
    Addresses addresses(destination, state.get_local_mac_address());
    Data data{};
    data[0] = static_cast<std::byte>(status);
    return Packet(addresses, 1, sequence, PacketType::SYNC, data);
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
