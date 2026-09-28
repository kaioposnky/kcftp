#include "common/infra/packet_codec.hpp"
#include "common/protocol/packet.hpp"
#include <cstdint>
#include <cstring>

namespace kcftp {

class PacketCodec : public IPacketCodec {
    std::size_t serializePacket(const Packet& packet, std::byte* output, std::size_t capacity) override {
        using std::byte;
        using std::size_t;

        size_t total = Packet::HEADER_SIZE + packet.size + Packet::CRC_SIZE;

        if (capacity < total) throw std::runtime_error("Buffer insuficiente para serializar o pacote!");

        size_t cursor = 0; // posição atual no buffer de saída

        // 1 de 9: Preamble
        Preamble preamble = FrameSync::preamble;
        for (size_t i = 0; i < preamble.size(); i++){
            output[cursor++] = byte{preamble[i]};
        }

        // 2 de 9: Start_Mark
        StartMark start_mark = FrameSync::start_mark;
        output[cursor++] = byte{start_mark};

        // 3 de 9: Origin Address
        Address sender_address = packet.addresses.sender_address;
        for (std::size_t i = 0; i < sender_address.size(); i++) {
            output[cursor++] = byte{sender_address[i]};
        }

        // 4 de 9: Destiny Address
        Address receiver_address = packet.addresses.receiver_address;
        for (std::size_t i = 0; i < receiver_address.size(); i++) {
            output[cursor++] = byte{receiver_address[i]};
        }

        // 5 de 9: Size
        Size size = packet.size;
        // Aqui eu transformo size em dois uint8_t e
        // faço v & 0xFF para pegar a parte baixa e v >> 8
        // para pegar a parte alta, separo em dois bytes no output
        output[cursor++] = byte{static_cast<std::uint8_t>(size >> 8)};
        output[cursor++] = byte{static_cast<std::uint8_t>(size & 0xFF)};

        // 6+7 de 9: Sequence e Type dividem o mesmo byte
        Sequence sequence = packet.sequence;
        PacketType type = packet.type;
        byte sequence_type_byte = byte{static_cast<std::uint8_t>((sequence << 4) | (static_cast<uint8_t>(type) & 0x0F))};
        output[cursor++] = sequence_type_byte;

        // 8 de 9: Data
        Data data = packet.data;
        for (std::size_t i = 0; i < packet.size; i++) {
            output[cursor++] = byte{data[i]};
        }

        // 9 de 9: CRC
        CRC crc = packet.crc;
        std::array<std::byte, 4> crc_bytes;
        std::memcpy(crc_bytes.data(), &crc, Packet::CRC_SIZE);
        for (std::size_t i = 0; i < Packet::CRC_SIZE; i++) {
            output[cursor++] = crc_bytes[i];
        }

        return cursor;
    }

    /**
     * @brief Converte bytes recebidos da transmissão em um objeto Packet
     *
     * "length" e o retorno do recvfrom, ja checado como nao-negativo
     *
     * @param input  Buffer com o pacote cru em bytes
     * @param length Tamanho do array do buffer de "input"
     * @return Packet com todos os campos preenchidos
     * @throws std::runtime_error se o pacote for malformado (curto, crc inválido,
     * size inválido)
     */
    Packet deserializePacket(const std::byte* input, std::size_t length) override {
        using std::byte;
        using std::size_t;

        // Garante que o buffer tenha o tamanho correto para um pacote
        if (length < Packet::MIN_PACKET_SIZE) throw std::runtime_error("Buffer insuficiente para serializar o pacote!");
        if (length > Packet::MAX_PACKET_SIZE) throw std::runtime_error("Buffer excede o tamanho máximo do pacote!");

        size_t cursor = 0; // posição atual no buffer de input

        // 1 de 7: Origin Address
        Address sender_address;
        for (std::size_t i = 0; i < sender_address.size(); i++) {
            sender_address[i] = static_cast<uint8_t>(input[cursor++]);
        }

        // 2 de 7: Destiny Address
        Address receiver_address;
        for (std::size_t i = 0; i < receiver_address.size(); i++) {
            receiver_address[i] = static_cast<uint8_t>(input[cursor++]);
        }

        // 3 de 7: Size
        // 2 bytes: high (bits 15-8) e low (bits 7-0)
        std::uint8_t high = static_cast<std::uint8_t>(input[cursor++]);
        std::uint8_t low  = static_cast<std::uint8_t>(input[cursor++]);
        Size size = (static_cast<std::uint16_t>(high) << 8) | low;


        // 4+5 de 7: Sequence e Type dividem o mesmo byte
        uint8_t sequence_type_byte = static_cast<std::uint8_t>(input[cursor++]);
        // 4 bits mais significativos para sequence, 4 bits menos significativos para type
        Sequence sequence = static_cast<Sequence>(sequence_type_byte >> 4);
        PacketType type = static_cast<PacketType>(sequence_type_byte & 0x0F);

        // 6 de 7: Data
        Data data;
        for (std::size_t i = 0; i < size; i++) {
            data[i] = byte{input[cursor++]};
        }

        // 7 de 7: CRC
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
};

}  // namespace kcftp
