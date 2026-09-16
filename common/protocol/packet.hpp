#pragma once

#include <array>
#include <cstdint>
#include <cstddef>
#include <stdexcept>

namespace kcftp {
    enum class PacketType : uint8_t {
        ACK,  // Confirmação: receptor confirma recebimento do pacote esperado
        NACK, // Confirmação negativa: pede retransmissão do pacote esperado
        ERROR, // Erro do protocolo: pacote inválido, CRC errado, estado inesperado
        OK,   // Resposta genérica de sucesso a um comando

        START_TRANSMISSION, // Abre a sessão
        END_TRANSMISSION,   // Fecha a sessão

        LS,  // Lista arquivos do diretório remoto atual
        LLS, // Lista arquivos do diretório local (executado no próprio cliente)
        CD,  // Muda o diretório remoto atual
        LCD, // Muda o diretório local (executado no próprio cliente)
        GET, // Baixa arquivo: remetente envia, receptor recebe
        PUT, // Envia arquivo: remetente transmite, receptor grava

        DATA // Payload da transmissão: pedaço do arquivo em transito
    };

    // Endereço MAC do host: 6 bytes.
    using Address = std::array<uint8_t, 6>;

    // Payload de dados: 117 bytes fixos; transmissões menores preenchem
    using Data = std::array<std::byte, 117>;

    // Preâmbulo: 17 bytes delimitam início de quadro
    using Preamble = std::array<std::byte, 17>;

    // Tamanho do payload: 2 bytes (uint16_t, 45 a 117 no DATA)
    using Size = uint16_t;

    // Marcador de início de quadro: 1 byte
    using StartMark = uint8_t;

    // Número de sequência: 4 bits
    using Sequence = uint8_t;

    // CRC de 4 bits: checagem de integridade do pacote
    using CRC = uint8_t;

    struct Addresses {
        Address receiver_address; // 6 bytes  — MAC de destino
        Address sender_address;   // 6 bytes  — MAC de origem

        Addresses(Address receiver, Address sender) : receiver_address(receiver), sender_address(sender) {}
    };

    struct FrameSync {
        static constexpr StartMark START_MARK_VALUE = 0x7E; // Inicia com 01111110

        Preamble preamble;        // 17 bytes — acordar receptor / sincronizar quadro
        StartMark start_mark;     // 1 byte   — delimita fim do preâmbulo

        FrameSync(Preamble preamble_, StartMark start_mark_) : preamble(preamble_), start_mark(start_mark_) {}
    };

    class Packet {
        public:
            static constexpr std::size_t DATA_MIN = 45; // Tamanho mínimo de 45 bytes por pacote
            static constexpr std::size_t DATA_MAX = 117; // Máximo de 117 bytes por pacote
            static constexpr std::size_t FRAMESYNC_SIZE = 18; // Qnt bytes de sincronização e quadro
            static constexpr std::size_t HEADER_SIZE = 15; // Qnt bytes depois do FrameSync e antes de Data (sequence e type dividem 1 byte)
            static constexpr std::size_t CRC_SIZE = 1; // Qnt bytes do CRC
            static constexpr std::size_t MAX_PACKET_SIZE = FRAMESYNC_SIZE + HEADER_SIZE + DATA_MAX + CRC_SIZE; // Tamanho máximo do pacote
            static constexpr std::size_t MIN_PACKET_SIZE = FRAMESYNC_SIZE + HEADER_SIZE + DATA_MIN + CRC_SIZE; // Tamanho mínimo do pacote
            static constexpr uint8_t PACKET_TYPES_COUNT = 13; // Número de tipos de pacote suportados

            FrameSync frame_sync;     // 18 bytes — preâmbulo + marcador de início de quadro
            Addresses addresses;      // 12 bytes — endereços de destino e origem
            Size size;                // 2 bytes  — bytes válidos em "data"
            Sequence sequence;        // 1 byte (4 bits baixos)   — nº de sequência do pacote
            PacketType type;          // 1 byte (4 bits baixos)   — tipo
            Data data;                // 45-117   — payload (completar com padding)
            CRC crc;                  // 1 byte (4 bits baixos)   — integridade

            // Construtor que inicializa todos os campos do pacote, deve vir dos dados do fio passados ao parser
            Packet(FrameSync frame_sync_, Addresses addresses_, Size size_,
                        Sequence sequence_, PacketType type_, Data data_, CRC crc_) :
                frame_sync(frame_sync_), addresses(addresses_), size(size_),
                sequence(sequence_), type(type_), data(data_), crc(crc_) {

                // No futuro melhorar a mensagem de resposta talvez
                if (!this->valid()) {
                    throw std::runtime_error("Invalid packet!");
                }

            }

            // Métodos para direcionar para lógica de funcionamento específica separada por
            // categorias de pacotes, comandos, controles e se esperam dados do transmissor
            // LS, CD, GET, PUT
            bool isCommand() const {
                switch (type) {
                    case PacketType::LS:
                    case PacketType::CD:
                    case PacketType::GET:
                    case PacketType::PUT:
                        return true;
                    default:
                        return false;
                }
            }

            // ACK, NACK, OK, ERROR
            bool isControl() const {
                switch (type) {
                    case PacketType::ACK:
                    case PacketType::NACK:
                    case PacketType::OK:
                    case PacketType::ERROR:
                        return true;
                    default:
                        return false;
                }
            }

            // GET, PUT, DATA, LS, CD
            bool expectsData() const {
                switch (type) {
                    case PacketType::GET:
                    case PacketType::PUT:
                    case PacketType::DATA:
                    case PacketType::LS:
                    case PacketType::CD:
                        return true;
                    default:
                        return false;
                }
            }

            // Implementar todas as validações necessárias
            bool valid() const {
                return validCRCValue() && validSequence() && validDataSize() && validType();
            }

        private:

            // Validar CRC do pacote
            bool validCRCValue() const {
                return crc <= 15; // É válido se usa apenas os 4 bits menos significativos
            }

            // Validar valor de sequência do pacote
            bool validSequence() const {
                return sequence <= 15; // É válido se usa apenas os 4 bits menos significativos
            }

            // Validar tamanho de dados do pacote
            bool validDataSize() const {
                // Se o pacote espera dados, o tamanho deve estar entre DATA_MIN e DATA_MAX
                if (this->expectsData()) {
                    return (size >= DATA_MIN && size <= DATA_MAX);
                }
                // Se não espera dados, o tamanho deve ser 0
                return size == 0;
            }

            // Validar tipo do pacote
            bool validType() const {
                // Valida se o tipo do pacote é um valor válido (0-PACKET_TYPES_COUNT)
                return static_cast<uint8_t>(type) < PACKET_TYPES_COUNT;
            }
    };

}
