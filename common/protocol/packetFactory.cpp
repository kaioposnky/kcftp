#pragma once  // mesma coisa do infdef, mas mais moderno
#include "packet_factory.hpp"

#include "packet.hpp"
#include "packetFactory.hpp"

kcftp::Packet PacketFactory::criarACK(kcftp::Sequence sequence) {
    // preenche o preambulo cm zero
    kcftp::Preamble preamble{};
    // declaro a struct ja passando o preambulo e o start mark, coisa de C++
    kcftp::FrameSync frame_sync(preamble, kcftp::FrameSync::START_MARK_VALUE);

    // mesma coisa para a struct Addresses
    kcftp::Address empty_address = {0};
    kcftp::Addresses addresses(empty_address, empty_address);

    // tamanho do pacote0 para ACK, pois não há dados
    // poderia passar zero direto, mas é mais legivel assim
    kcftp::Size size = 0;

    // O tipo do pacote e ACK, fazendo assim para ficar mais legivel
    kcftp::PacketType type = kcftp::PacketType::ACK;

    // bffer de dados vazio, pois não há payload em um pacote ACK
    kcftp::Data data{};

    // nao tem crc
    kcftp::CRC crc = 0;

    // retornamos o pacote completo montado
    return kcftp::Packet(frame_sync, addresses, size, sequence, type, data, crc);
}

kcftp::Packet PacketFactory::criarNACK(kcftp::Sequence sequence) {



    return kcftp::Packet(frame_sync, addresses, size, sequence, type, data, crc);    
}

kcftp::Packet PacketFactory::criarDATA(kcftp::Sequence sequence, kcftp::Size tamanho,
     const std::byte* buffer) {}
