#pragma once

#include "packet.hpp"
#include <cstddef>

namespace codec {
    using kcftp::Packet;

    /**
     * @brief Converte um Packet em bytes prontos para transmissão
     *
     * Ordem no fio: preamble(17) + start_mark(1) + MACs(12) + size(2, big-endian)
     * + sequence/type(1) + data(size bytes) + crc(1). O padding de "data" nao vai
     *
     * @param packet   Pacote a ser serializado
     * @param output   Buffer de destino, com no minimo MAX_PACKET_SIZE bytes
     * @param capacity Tamanho do array do buffer de "output"
     * @return Qnt. bytes escritos
     * @throws std::runtime_error se capacity < (tamanho do pacote)
     */
    std::size_t serializePacket(const Packet& packet, std::byte* output, std::size_t capacity);

    /**
     * @brief Converte bytes recebidos da transmissão em um objeto Packet
     *
     * "length" e o retorno do recvfrom, ja checado como nao-negativo
     *
     * @param input  Buffer com o pacote cru em bytes
     * @param length Tamanho do array do buffer de "input"
     * @return Packet com todos os campos preenchidos
     * @throws std::runtime_error se o pacote for malformado (curto, start_mark
     *         errado, tipo ou size inválidos)
     */
    Packet deserializePacket(const std::byte* input, std::size_t length);
}
