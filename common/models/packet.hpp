#include <array>
#include <cstdint>
using std::array;
using std::byte;
using std::size_t;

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
typedef array<uint8_t, 6> Address;

// Payload de dados: 117 bytes fixos; transmissões menores preenchem
typedef array<byte, 117> Data;

// Preâmbulo: 17 bytes delimitam início de quadro
typedef array<byte, 17> Preamble;

// Tamanho do payload: 2 bytes (uint16_t, 45 a 117 no DATA)
typedef uint16_t Size;

// Marcador de início de quadro: 1 byte
typedef uint8_t StartMark;

// Número de sequência: 4 bits
typedef uint8_t Sequence;

// CRC de 4 bits: checagem de integridade do pacote
typedef uint8_t CRC;

struct KCFTPPacket {
    static constexpr size_t PREAMBLE_SIZE = 17;
    static constexpr size_t DATA_MIN = 45;
    static constexpr size_t DATA_MAX = 117;
    static constexpr size_t HEADER_SIZE = 33;
    static constexpr uint8_t START_MARK_VALUE = 0x7E;

    Preamble preamble;        // 17 bytes — acordar receptor / sincronizar quadro
    StartMark start_mark;     // 1 byte   — delimita fim do preâmbulo
    Address receiver_address; // 6 bytes  — MAC de destino
    Address sender_address;   // 6 bytes  — MAC de origem
    Size size;                // 2 bytes  — bytes válidos em "data"
    Sequence sequence;        // 4 bits   — nº de sequência do pacote
    PacketType type;          // 4 bits   — tipo
    Data data;                // 45-117   — payload (completar com padding)
    CRC crc;                  // 4 bits   — integridade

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
    // GET, PUT, DATA
    bool expectsData() const {
        switch (type) {
            case PacketType::GET:
            case PacketType::PUT:
            case PacketType::DATA:
                return true;
            default:
                return false;
        }
    }

    // Implementar todas as validações necessárias
    bool valid() {
        return validSize(data.size()) && validCRC();
    }

    // Validar tamanho dos dados do pacote
    static bool validSize(size_t size) {
        return size >= DATA_MIN && size <= DATA_MAX;
    }

    // Validar CRC do pacote
    bool validCRC() {
        return true;
        // return crc == calculateCRC(data);
    }
};
