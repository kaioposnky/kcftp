#include "common/infra/codec/packet_codec.hpp"
#include "common/protocol/packet.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace kcftp {


std::size_t PacketCodec::serializePacket(const Packet& packet, std::byte* output, std::size_t capacity) {
    using std::byte;
    using std::size_t;

    size_t total = Packet::HEADER_SIZE + std::max<std::size_t>(packet.getSize(), Packet::DATA_MIN) + Packet::CRC_SIZE;

    if (capacity < total) throw std::runtime_error("Buffer insuficiente para serializar o pacote!");

    size_t cursor = 0; // posição atual no buffer de saída

    // 1 de 8: Destiny Address
    Address receiver_address = packet.getAddresses().receiver_address;
    for (std::size_t i = 0; i < receiver_address.size(); i++) {
        output[cursor++] = byte{receiver_address[i]};
    }

    // 2 de 8: Origin Address
    Address sender_address = packet.getAddresses().sender_address;
    for (std::size_t i = 0; i < sender_address.size(); i++) {
        output[cursor++] = byte{sender_address[i]};
    }

    // 3 de 8: Bytes de pacote Ethernet (0x88B5)
    output[cursor++] = static_cast<byte>(Packet::ETHER_TYPE >> 8);
    output[cursor++] = static_cast<byte>(Packet::ETHER_TYPE & 0xFF);

    // 4+5 de 8: Sequence e Type dividem o mesmo byte
    // primeiro byte da area de dados do pacote Ethernet (byte 14 do quadro)
    Sequence sequence = packet.getSequence();
    PacketType type = packet.getType();
    byte sequence_type_byte = byte{static_cast<std::uint8_t>((sequence << 4) | (static_cast<uint8_t>(type) & 0x0F))};
    output[cursor++] = sequence_type_byte;

    // 6 de 8: Size
    Size size = packet.getSize();
    // Aqui eu transformo size em dois uint8_t e
    // faço v & 0xFF para pegar a parte baixa e v >> 8
    // para pegar a parte alta, separo em dois bytes no output
    output[cursor++] = byte{static_cast<std::uint8_t>(size >> 8)};
    output[cursor++] = byte{static_cast<std::uint8_t>(size & 0xFF)};

    // 7 de 8: Data
    // Escreve no minimo DATA_MIN bytes: pacote curto (ACK, ultimo pedaco de arquivo)
    // e completado com zeros para a mensagem nao ficar abaixo do tamanho minimo.
    // "size" continua dizendo quantos desses bytes sao reais
    Data data = packet.getData();
    std::size_t written = 0;
    for (; written < packet.getSize(); written++) {
        output[cursor++] = byte{data[written]};
    }
    for (; written < Packet::DATA_MIN; written++) {
        output[cursor++] = byte{0};
    }

    // 8 de 8: CRC (big-endian, mesma ordem em que o deserialize le)
    CRC crc = packet.getCRC();
    output[cursor++] = byte{static_cast<std::uint8_t>((crc >> 24) & 0xFF)};
    output[cursor++] = byte{static_cast<std::uint8_t>((crc >> 16) & 0xFF)};
    output[cursor++] = byte{static_cast<std::uint8_t>((crc >> 8) & 0xFF)};
    output[cursor++] = byte{static_cast<std::uint8_t>(crc & 0xFF)};

    return cursor;
}

Packet PacketCodec::deserializePacket(const std::byte* input, std::size_t length) {
    using std::byte;
    using std::size_t;

    // Garante que o buffer tenha o tamanho correto para um pacote
    if (length < Packet::MIN_PACKET_SIZE) throw std::runtime_error("Buffer insuficiente para serializar o pacote!");
    if (length > Packet::MAX_PACKET_SIZE) throw std::runtime_error("Buffer excede o tamanho máximo do pacote!");

    size_t cursor = 0; // posição atual no buffer de input

    // 1 de 8: Destiny Address (bytes 0..5 do quadro)
    Address receiver_address;
    for (std::size_t i = 0; i < receiver_address.size(); i++) {
        receiver_address[i] = static_cast<uint8_t>(input[cursor++]);
    }

    // 2 de 8: Origin Address (bytes 6..11 do quadro)
    Address sender_address;
    for (std::size_t i = 0; i < sender_address.size(); i++) {
        sender_address[i] = static_cast<uint8_t>(input[cursor++]);
    }

    // 3 de 8: Pula os dois bytes de EtherType
    cursor += 2;

    // 4+5 de 8: Sequence e Type dividem o mesmo byte
    // primeiro byte da area de dados do pacote Ethernet (byte 14 do quadro)
    uint8_t sequence_type_byte = static_cast<std::uint8_t>(input[cursor++]);
    // 4 bits mais significativos para sequence, 4 bits menos significativos para type
    Sequence sequence = static_cast<Sequence>(sequence_type_byte >> 4);
    PacketType type = static_cast<PacketType>(sequence_type_byte & 0x0F);

    // 6 de 8: Size
    // 2 bytes: high (bits 15-8) e low (bits 7-0)
    std::uint8_t high = static_cast<std::uint8_t>(input[cursor++]);
    std::uint8_t low  = static_cast<std::uint8_t>(input[cursor++]);
    Size size = (static_cast<std::uint16_t>(high) << 8) | low;

    // 7 de 8: Data
    // A area de dados no fio tem no minimo DATA_MIN bytes (zeros quando o pacote e
    // curto); "size" diz quantos desses bytes sao reais.
    // O tamanho e checado ANTES de usar "size" como indice: um size corrompido
    // escreveria fora do array
    const std::size_t data_written = std::max<std::size_t>(size, Packet::DATA_MIN);
    if (length < Packet::HEADER_SIZE + data_written + Packet::CRC_SIZE)
        throw std::runtime_error("Pacote menor que o tamanho minimo esperado!");

    Data data;
    for (std::size_t i = 0; i < size; i++) {
        data[i] = byte{input[cursor++]};
    }

    // 8 de 8: CRC
    // Pula o padding de zeros da area de dados para chegar no CRC:
    // o tamanho escrito no fio e a area de dados completa, nao o "size"
    cursor = Packet::HEADER_SIZE + data_written;

    // CRC ocupa 4 bytes, mas o byte é mascarado para usar apenas os 4 bits menos significativos
    CRC crc = 0;
    for (std::size_t i = 0; i < Packet::CRC_SIZE; i++) {
        // A cada iteração, o byte é deslocado para a esquerda e o novo byte é OR'd com o CRC
        crc = (crc << 8) | static_cast<CRC>(input[cursor++]);
    };

    // Monta FrameSync e Addresses para criar o pacote
    Addresses addresses(receiver_address, sender_address);

    // Preenche os dados do pacote
    Packet packet(addresses, size, sequence, type, data, crc);

    return packet;

}

}  // namespace kcftp
