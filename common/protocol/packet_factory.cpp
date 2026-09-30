
#include <cstring>

#include "common/protocol/packet_factory.hpp"

#include "common/protocol/packet.hpp"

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
    // inicia a struct Addresses
    Address empty_address = {0};
    Addresses addresses(empty_address, empty_address);

    // tamanho do pacote0 para ACK, pois não há dados
    // poderia passar zero direto, mas é mais legivel assim
    Size size = 0;

    // mesma coisa do ACK, mas muda o tipo aqui
    PacketType type = PacketType::NACK;

    // bffer de dados vazio, pois não há payload em um pacote ACK
    Data data{};

    // nao tem crc
    CRC crc = 0;

    // retornamos o pacote completo montado
    // return Packet(addresses, size, sequence, type, data);
    return Packet(addresses, size, sequence, type, data, crc);
}

Packet PacketFactory::criarDATA(Sequence sequence, Size size, const std::byte* buffer) {
    // inicia a struct Addresses
    Address empty_address = {0};
    Addresses addresses(empty_address, empty_address);

    // tipo do pacote
    PacketType type = PacketType::DATA;

    // bffer de dados vazio, por hora
    Data data{};

    // Copiamos os bytes da memoria bruta para a nossa estrutura de dados
    // Validamos se buffer não nulo e se o tamanho é maior que zero por segurança
    if (buffer != nullptr && size > 0) {
        std::memcpy(data.data(), buffer, size);  // tratar buffer antes de ele entrar aqui pra nao dar erro
    } else
        throw std::runtime_error("Packet Factory erro de memcpy buffer para data");

    CRC crc = 0; // kaio, seria legal se o crc fosse calculado aqui ja

    // return Packet(addresses, size, sequence, type, data);
    return Packet(addresses, size, sequence, type, data, crc);
}

}  // namespace kcftp
