#include "codec.hpp"
#include "packet.hpp"
#include <cstdint>

namespace codec {

    std::size_t serializePacket(const Packet& packet, std::byte* output, std::size_t capacity){
        using std::byte;
        using std::size_t;

        size_t total = Packet::FRAMESYNC_SIZE + Packet::HEADER_SIZE + packet.size + Packet::CRC_SIZE;

        if (capacity < total) throw std::runtime_error("Buffer insuficiente para serializar o pacote!");

        size_t cursor = 0; // posição atual no buffer de saída

        // 1 de 9: Preamble
        kcftp::Preamble preamble = packet.frame_sync.preamble;
        for (size_t i = 0; i < preamble.size(); i++){
            output[cursor++] = byte{preamble[i]};
        }

        // 2 de 9: Start_Mark
        kcftp::StartMark start_mark = packet.frame_sync.start_mark;
        output[cursor++] = byte{start_mark};

        // 3 de 9: Origin Address
        kcftp::Address sender_address = packet.addresses.sender_address;
        for (std::size_t i = 0; i < sender_address.size(); i++) {
            output[cursor++] = byte{sender_address[i]};
        }

        // 4 de 9: Destiny Address
        kcftp::Address receiver_address = packet.addresses.receiver_address;
        for (std::size_t i = 0; i < receiver_address.size(); i++) {
            output[cursor++] = byte{receiver_address[i]};
        }

        // 5 de 9: Size
        kcftp::Size size = packet.size;
        // Aqui eu transformo size em dois uint8_t e
        // faço v & 0xFF para pegar a parte baixa e v >> 8
        // para pegar a parte alta, separo em dois bytes no output
        output[cursor++] = byte{static_cast<std::uint8_t>(size >> 8)};
        output[cursor++] = byte{static_cast<std::uint8_t>(size & 0xFF)};

        // 6+7 de 9: Sequence e Type dividem o mesmo byte
        kcftp::Sequence sequence = packet.sequence;
        kcftp::PacketType type = packet.type;
        byte sequence_type_byte = byte{static_cast<std::uint8_t>((sequence << 4) | (static_cast<uint8_t>(type) & 0x0F))};
        output[cursor++] = sequence_type_byte;

        // 8 de 9: Data
        kcftp::Data data = packet.data;
        for (std::size_t i = 0; i < packet.size; i++) {
            output[cursor++] = byte{data[i]};
        }

        // 9 de 9: CRC
        kcftp::CRC crc = packet.crc;
        output[cursor++] = byte{crc};

        return cursor;
    }

    Packet deserializePacket(const std::byte* input, std::size_t length){
        using std::byte;
        using std::size_t;

        // Garante que o buffer tenha o tamanho correto para um pacote
        if (length < Packet::MIN_PACKET_SIZE) throw std::runtime_error("Buffer insuficiente para serializar o pacote!");
        if (length > Packet::MAX_PACKET_SIZE) throw std::runtime_error("Buffer excede o tamanho máximo do pacote!");

        size_t cursor = 0; // posição atual no buffer de input

        // 1 de 9: Preamble
        kcftp::Preamble preamble;
        for (size_t i = 0; i < preamble.size(); i++){
            preamble[i] = input[cursor++];
        }

        // 2 de 9: Start_Mark
        kcftp::StartMark start_mark = static_cast<kcftp::StartMark>(input[cursor++]);

        // 3 de 9: Origin Address
        kcftp::Address sender_address;
        for (std::size_t i = 0; i < sender_address.size(); i++) {
            sender_address[i] = static_cast<uint8_t>(input[cursor++]);
        }

        // 4 de 9: Destiny Address
        kcftp::Address receiver_address;
        for (std::size_t i = 0; i < receiver_address.size(); i++) {
            receiver_address[i] = static_cast<uint8_t>(input[cursor++]);
        }

        // 5 de 9: Size
        // 2 bytes: high (bits 15-8) e low (bits 7-0)
        std::uint8_t high = static_cast<std::uint8_t>(input[cursor++]);
        std::uint8_t low  = static_cast<std::uint8_t>(input[cursor++]);
        kcftp::Size size = (static_cast<std::uint16_t>(high) << 8) | low;


        // 6+7 de 9: Sequence e Type dividem o mesmo byte
        uint8_t sequence_type_byte = static_cast<std::uint8_t>(input[cursor++]);
        // 4 bits mais significativos para sequence, 4 bits menos significativos para type
        kcftp::Sequence sequence = static_cast<kcftp::Sequence>(sequence_type_byte >> 4);
        kcftp::PacketType type = static_cast<kcftp::PacketType>(sequence_type_byte & 0x0F);

        // 8 de 9: Data
        kcftp::Data data;
        for (std::size_t i = 0; i < size; i++) {
            data[i] = byte{input[cursor++]};
        }

        // 9 de 9: CRC
        // CRC ocupa 4 bits, mas o byte é mascarado para usar apenas os 4 bits menos significativos
        uint8_t crc_byte = static_cast<std::uint8_t>(input[cursor++]);
        kcftp::CRC crc = static_cast<kcftp::CRC>(crc_byte & 0x0F);

        // Monta FrameSync e Addresses para criar o pacote
        kcftp::FrameSync frame_sync(preamble, start_mark);
        kcftp::Addresses addresses(sender_address, receiver_address);

        // Preenche os dados do pacote
        kcftp::Packet packet(frame_sync, addresses, size, sequence, type, data, crc);

        return packet;

    }
}
