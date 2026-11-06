#include "server/services/command_service.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <stdexcept>

namespace kcftp {

CommandService::CommandService(FileManagerService& files, PacketFactory& factory)
    : factory(factory), files(files) {}

std::optional<Packet> CommandService::processPacket(const Packet& packet) {
    // comando novo, descarta stream anterior e começa a resposta
    // na mesma sequência do pedido
    if (packet.isCommand()) {
        resetStream();
        next_sequence = packet.getSequence();
    }
    return dispatch(packet);
}

std::optional<Packet> CommandService::nextResponse() {
    // qualquer erro de leitura no meio do stream vira ERROR
    try {
        return advanceStream();
    } catch (const std::exception& ex) {
        return failStream(ex.what());
    }
}

void CommandService::abortResponse() {
    resetStream();
}

std::optional<Packet> CommandService::dispatch(const Packet& packet) {
    switch (packet.getType()) {
        case PacketType::CD:
            return handleCd(packet);

        case PacketType::LS:
        case PacketType::GET:
        case PacketType::PUT:
        default:
            // LS, GET e PUT entram nos próximos passos.
            return std::nullopt;
    }
}

std::optional<Packet> CommandService::handleCd(const Packet& packet) {
    if (packet.getSize() == 0) return errorResponse(packet, "CD sem tamanho fornecido.");

    std::string path(reinterpret_cast<const char*>(packet.getData().data()), packet.getSize());

    // tenta alterar o caminho, todas as validações ocorrem aqui, se der qualquer problema retorna erro
    try {
        files.set_current_path(path);
        return factory.criarOK(packet.getSequence());
    } catch (const std::exception& ex) {
        return errorResponse(packet, ex.what());
    }
}

std::optional<Packet> CommandService::advanceStream() {
    switch (stream) {
        case Stream::File:
            return nextFilePacket();

        case Stream::None:
        case Stream::Listing:
            // Listing entra com o LS
            return std::nullopt;
    }
    return std::nullopt;
}

std::optional<Packet> CommandService::nextFilePacket() {
    // sem arquivo aberto não tem o que mandar
    if (!sending_file.has_value()) return std::nullopt;

    // primeira chamada do stream: abre a transmissão com START
    if (!stream_started) {
        stream_started = true;
        return startPacket(takeSequence());
    }

    // lê no máximo 117 bytes; se voltou vazio é porque o arquivo acabou
    const auto chunk = sending_file->read_bytes(file_offset, file_offset + Packet::DATA_MAX);
    if (chunk.empty()) return endPacket(takeSequence());

    file_offset += chunk.size();
    return dataPacket(takeSequence(), chunk);
}

Packet CommandService::failStream(const std::string& message) {
    // o stream já era, mas ainda dá pra avisar o cliente com ERROR
    const Packet error = errorPacket(takeSequence(), message);
    resetStream();
    return error;
}

Sequence CommandService::takeSequence() {
    // pega a atual e já deixa a próxima pronta pra quem chamar depois
    const Sequence current = next_sequence;
    next_sequence = static_cast<Sequence>((next_sequence + 1) & 0x0F);
    return current;
}

void CommandService::resetStream() {
    stream = Stream::None;
    stream_started = false;
    sending_file.reset();  // fecha o arquivo se tiver aberto
    file_offset = 0;
}

Packet CommandService::startPacket(Sequence sequence) {
    return factory.criarSTART_TRANSMISSION(sequence);
}

Packet CommandService::dataPacket(Sequence sequence, const std::vector<char>& content) {
    // quem chama não pode passar de 117; cortar calado esconderia bug
    if (content.size() > Packet::DATA_MAX) {
        throw std::length_error("conteúdo maior que o limite de 117 bytes");
    }

    Data data{};
    for (std::size_t i = 0; i < content.size(); i++) {
        data[i] = static_cast<std::byte>(content[i]);
    }
    return factory.criarDATA(sequence, static_cast<Size>(content.size()), data);
}

Packet CommandService::endPacket(Sequence sequence) {
    return factory.criarEND_TRANSMISSION(sequence);
}

Packet CommandService::errorPacket(Sequence sequence, const std::string& message) {
    Data data{};
    // Para cada caracter da mensagem é feita uma conversão para byte simples
    const auto count = std::min<std::size_t>(message.size(), Packet::DATA_MAX);
    for (std::size_t i = 0; i < count; i++) {
        data[i] = static_cast<std::byte>(message[i]);
    }
    return factory.criarERROR(sequence, static_cast<Size>(count), data);
}

Packet CommandService::errorResponse(const Packet& request, const std::string& message) {
    // é resposta de um pedido, então usa a sequência dele
    return errorPacket(request.getSequence(), message);
}

}  // namespace kcftp
