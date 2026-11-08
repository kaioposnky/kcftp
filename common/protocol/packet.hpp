#pragma once

#include "common/exceptions/packet/invalid_crc.hpp"
#include "common/exceptions/packet/invalid_sequence.hpp"
#include "common/exceptions/packet/invalid_type.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace kcftp {

enum class PacketType : uint8_t {
    ACK,  // Confirmação: receptor confirma recebimento do pacote esperado
    NACK, // Confirmação negativa: pede retransmissão do pacote esperado
    ERROR, // Erro do protocolo: pacote inválido, CRC errado, estado inesperado
    OK,   // Resposta genérica de sucesso a um comando

    START_TRANSMISSION, // Abre a sessão
    END_TRANSMISSION,   // Fecha a sessão

    LS,  // Lista arquivos do diretório remoto atual
    CD,  // Muda o diretório remoto atual
    GET, // Baixa arquivo: remetente envia, receptor recebe
    PUT, // Envia arquivo: remetente transmite, receptor grava

    DATA, // Payload da transmissão: pedaço do arquivo em transito
    SYNC  // Solicitação de sincronização da sessão
};

// Primeiro byte de Data em pacotes SYNC
enum class SyncType : uint8_t {
    REQUEST = 0,
    ACCEPTED = 1,
    BUSY = 2,
    CLOSE = 3,
    CLOSED = 4
};

// Endereço MAC do host: 6 bytes.
using Address = std::array<uint8_t, 6>;

// Endereço Ethernet para todos os hosts da rede local.
inline constexpr Address BROADCAST_ADDRESS{0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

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

inline constexpr Sequence MAX_SEQUENCE = 15;

// Depois de 15, a sequência volta para 0
inline constexpr Sequence nextSequence(Sequence sequence) {
    return sequence == MAX_SEQUENCE ? 0 : static_cast<Sequence>(sequence + 1);
}

// CRC de 4 bytes: checagem de integridade do pacote
using CRC = uint32_t;

struct Addresses {
    Address receiver_address; // 6 bytes  — MAC de destino
    Address sender_address;   // 6 bytes  — MAC de origem

    Addresses(Address receiver, Address sender) : receiver_address(receiver), sender_address(sender) {}
};

// Erros de validação de pacote vivem em common/exceptions/packet/.

class Packet {
    public:
        static constexpr std::size_t DATA_MIN = 45; // Tamanho mínimo de 45 bytes por pacote
        static constexpr std::size_t DATA_MAX = 117; // Máximo de 117 bytes por pacote
        static constexpr std::size_t HEADER_SIZE = 17; // Qnt bytes antes de Data: MACs(12) + ethertype(2) + sequence/type(1) + size(2)
        static constexpr std::size_t CRC_SIZE = 4; // Qnt bytes do CRC
        static constexpr std::size_t MAX_PACKET_SIZE = HEADER_SIZE + DATA_MAX + CRC_SIZE; // Tamanho máximo do pacote
        static constexpr std::size_t MIN_PACKET_SIZE = HEADER_SIZE + DATA_MIN + CRC_SIZE; // Tamanho mínimo do pacote
        static constexpr uint8_t PACKET_TYPES_COUNT = 12; // Número de tipos de pacote suportados
        static constexpr uint16_t ETHER_TYPE = 0x7777; // EtherType do protocolo

        // Getters: campos definidos só na construção, sem setter
        const Addresses& getAddresses() const { return addresses; }
        Size getSize() const { return size; }
        Sequence getSequence() const { return sequence; }
        PacketType getType() const { return type; }
        const Data& getData() const { return data; }
        CRC getCRC() const { return crc; }

        // Confere os endereços e a sequência esperados para o pacote recebido
        bool matchesExpected(const Address& sender, const Address& receiver, Sequence expected) const {
            return addresses.sender_address == sender && addresses.receiver_address == receiver && sequence == expected;
        }

        // Construtor que inicializa todos os campos do pacote, deve vir dos dados do fio passados ao parser
        Packet(Addresses addresses_, Size size_,
                    Sequence sequence_, PacketType type_, Data data_, CRC crc_) :
            addresses(addresses_), size(size_),
            sequence(sequence_), type(type_), data(data_), crc(crc_) {
            ensureValid();
        }

        // Construtor que inicializa todos os campos menos crc, para ser criado pelo código e não pelo fio
        Packet(Addresses addresses_, Size size_,
                    Sequence sequence_, PacketType type_, Data data_) :
            addresses(addresses_), size(size_),
            sequence(sequence_), type(type_), data(data_){
            crc = calculateCRC();
            ensureValid();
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

        // Nome do comando para exibição
        const char* commandName() const {
            switch (type) {
                case PacketType::CD: return "CD";
                case PacketType::LS: return "LS";
                case PacketType::GET: return "GET";
                case PacketType::PUT: return "PUT";
                default: return "desconhecido";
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
            return validateCRC() && validSequence() && validType();
        }

    private:
        Addresses addresses;      // 12 bytes — endereços de destino e origem
        Size size;                // 2 bytes  — bytes válidos em "data"
        Sequence sequence;        // 1 byte (4 bits baixos)   — nº de sequência do pacote
        PacketType type;          // 1 byte (4 bits baixos)   — tipo
        Data data;                // 45-117   — payload (completar com padding)
        CRC crc;                  // 4 bytes  — integridade

        // Valida todos os campos e lança a exceção específica do primeiro inválido
        void ensureValid() const {
            if (!validateCRC()) throw InvalidCRCException(crc);
            if (!validSequence()) throw InvalidSequenceException(sequence);
            if (!validType()) throw InvalidTypeException(static_cast<uint8_t>(type));
        }

        // Validar valor de sequência do pacote
        bool validSequence() const {
            return sequence <= MAX_SEQUENCE; // A sequência ocupa 4 bits
        }

        // Validar tipo do pacote
        bool validType() const {
            // Valida se o tipo do pacote é um valor válido (0-PACKET_TYPES_COUNT)
            return static_cast<uint8_t>(type) < PACKET_TYPES_COUNT;
        }

        // Validar CRC do pacote
        bool validateCRC() const {
            auto calculated_crc = calculateCRC();
            uint8_t b1_calc_amount = 0;

            // conta a quantidade de bits 1 no crc calculado
            while (calculated_crc > 0) {
                calculated_crc &= (calculated_crc-1);
                b1_calc_amount++;
            }

            uint8_t b1_this_amount = 0;
            // conta a quantidade de bits 1 no crc do pacote
            // usa uma copia: alterar "crc" aqui zeraria o membro e o valor
            // que sai no fio seria sempre 0
            CRC crc_copy = crc;
            while (crc_copy > 0) {
                crc_copy &= (crc_copy-1);
                b1_this_amount++;
            }

            if (b1_calc_amount % 2 != b1_this_amount % 2){
                return false;
            }
            return true;
        }

        CRC calculateCRC() const {
            // Caso base em que CRC não guarda dados
            if(size == 0){
                return CRC{};
            }

            size_t calculated_crc = 0;
            const size_t offset = sizeof(uint32_t);
            const size_t iterations = size / offset;
            for (size_t i = 0; i < iterations; i ++) {
                uint32_t data_val = 0;
                // copia 4 bytes de data para data_val
                memcpy(&data_val, &data[i*offset], offset);
                // Operação ^= é um XOR
                // Faço XOR do valor atual do CRC,
                // que atualiza o resultado da paridade
                // a cada iteração do loop
                calculated_crc ^= data_val;
            };

            return calculated_crc;
        }

};

}
