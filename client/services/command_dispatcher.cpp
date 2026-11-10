#include "client/services/command_dispatcher.hpp"
#include "common/infra/network/network_service.hpp"
#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/protocol/packet.hpp"
#include "common/infra/timeout/timeout_service.hpp"
#include <chrono>
#include <cstring>
#include <optional>
#include <string>

namespace kcftp {

namespace {

// Teto da listagem juntada no cliente
constexpr std::size_t MAX_LISTING_SIZE = 1024 * 1024;
// O servidor tenta 3 vezes, então a espera por um pacote cobre a retransmissão dele
constexpr std::size_t MAX_RECEIVE_ATTEMPTS = 3;

}  // namespace

CommandDispatcher::CommandDispatcher(AppState& state, PacketFactory& factory, StopAndWaitSender& sender,
                                     NetworkService& network, Sequence sequence)
    : factory(factory), state(state), sender(sender), network(network), sequence(sequence) {}

NetworkSendResponse CommandDispatcher::changeDirectory(const std::string& path) {
    // O caminho precisa caber inteiro no Data do comando
    if (path.empty() || path.size() > Packet::DATA_MAX) {
        return {NetworkSendStatus::ProtocolError, 0, "O caminho deve ter entre 1 e 117 bytes!"};
    }

    Data data{};
    // Copia o caminho no Data
    std::memcpy(data.data(), path.data(), path.size());
    const Packet cd_request = factory.criarCD(getSequence(), static_cast<Size>(path.size()), data);
    // Envia o pacote e aguarda a resposta
    return sender.sendAndWaitResponse(cd_request);
}

PacketReceiveResult CommandDispatcher::waitServerPacket(const Addresses& addresses) {
    TimeoutService timeout{std::chrono::milliseconds(network.getTimeoutMs() * MAX_RECEIVE_ATTEMPTS)};
    while (!timeout.expired()) {
        const auto remaining = timeout.remainingMilliseconds();
        // Receber com 0 usaria o timeout padrão do socket
        if (remaining == 0) break;
        auto received = network.receivePacket(remaining);
        // Timeout, pacote corrompido e erro de socket voltam para quem chamou decidir
        if (received.status != PacketIoStatus::Ok) return received;

        // Só aceita pacote do servidor da sessão destinado a este cliente
        const auto& brightness = received.packet->getAddresses();
        if (brightness.sender_address == addresses.receiver_address &&
            brightness.receiver_address == addresses.sender_address) {
            return received;
        }
    }
    return {PacketIoStatus::Timeout, std::nullopt, 0};
}

PacketReceiveResult CommandDispatcher::waitAndRetransmitPacket(const Packet& request) {
    for (std::size_t i = 0; i < MAX_RECEIVE_ATTEMPTS; ++i) {
        // Envia o pedido e espera a resposta
        if (network.sendPacket(request) != PacketIoStatus::Ok) {
            return {PacketIoStatus::SocketError, std::nullopt, 0};
        }
        const auto received = waitServerPacket(request.getAddresses());
        // Se a resposta chegou, devolve sem retransmitir
        if (received.status == PacketIoStatus::Ok) return received;
        // Erro de socket não adianta retransmitir
        if (received.status == PacketIoStatus::SocketError || received.status == PacketIoStatus::SocketClosed) {
            return received;
        }
        // Timeout ou pacote inválido: continua na próxima iteração
    }
    // Tentativas esgotadas, retorna timeout
    return {PacketIoStatus::Timeout, std::nullopt, 0};
}

PacketResult CommandDispatcher::handlePacket(const Addresses& addresses, const Packet& packet,
                                               Sequence& last_sequence, PacketType& last_packet_type,
                                               bool ack_end) {
    // Se o ACK se perdeu, confirma o pacote anterior sem copiar os dados de novo
    if (packet.matchesExpected(addresses.receiver_address, addresses.sender_address, last_sequence) &&
        packet.getType() == last_packet_type) {
        if (network.sendPacket(factory.criarACK(last_sequence)) != PacketIoStatus::Ok) {
            return PacketResult::SocketError;
        }
        return PacketResult::Ignored;
    }
    // Sequência errada, ignora e espera o próximo pacote
    if (!packet.matchesExpected(addresses.receiver_address, addresses.sender_address,
                                nextSequence(last_sequence))) {
        return PacketResult::Ignored;
    }
    // Tipo inesperado, ignora e espera o próximo pacote
    if (packet.getType() != PacketType::DATA && packet.getType() != PacketType::END_TRANSMISSION) {
        return PacketResult::Ignored;
    }
    if (packet.getType() == PacketType::DATA) {
        if (network.sendPacket(factory.criarACK(packet.getSequence())) != PacketIoStatus::Ok) {
            return PacketResult::SocketError;
        }
        last_sequence = packet.getSequence();
        last_packet_type = PacketType::DATA;
        return PacketResult::Data;
    }
    // END_TRANSMISSION
    if (ack_end) {
        if (network.sendPacket(factory.criarACK(packet.getSequence())) != PacketIoStatus::Ok) {
            return PacketResult::SocketError;
        }
    }
    last_sequence = packet.getSequence();
    last_packet_type = PacketType::END_TRANSMISSION;
    sequence.after(packet.getSequence());
    return PacketResult::End;
}


ListDirectoryResult CommandDispatcher::listDirectory() {
    const Packet request = factory.criarLS(getSequence());

    // O sender retransmite o pedido e espera DATA ou ERROR
    const auto result = sender.sendAndWaitResponse(request);
    // Aqui retorno erro de protocolo porque não deveria retornar nem OK nem ACK
    if (result.status == NetworkSendStatus::Completed || result.status == NetworkSendStatus::Acknowledged) {
        return {NetworkSendStatus::ProtocolError, "", result.message};
    }
    if (result.status != NetworkSendStatus::Started || !result.packet) {
        return {result.status, "", result.message};
    }
    return receiveData2(request, *result.packet);
}

ListDirectoryResult CommandDispatcher::receiveData2(const Packet& request, const Packet& first) {
    // O primeiro DATA responde ao LS e usa a sequência do pedido
    std::string content;
    content.reserve(256);
    content.append(reinterpret_cast<const char*>(first.getData().data()), first.getSize());
    if (network.sendPacket(factory.criarACK(first.getSequence())) != PacketIoStatus::Ok) {
        return {NetworkSendStatus::SocketError, "", "Falha ao confirmar DATA!"};
    }
    Sequence last_sequence = first.getSequence();
    PacketType last_packet_type = PacketType::DATA;

    // Loop para receber os dados
    while(true) {

        // Ler os dados retornados
        const auto response = waitServerPacket(request.getAddresses());

        if (response.status == PacketIoStatus::Timeout){
            return {NetworkSendStatus::Timeout, "", "Tempo expirado ao obter dados!"};
        }

        if (response.status == PacketIoStatus::InvalidPacket){
            continue; // Pacote inválido, espera timeout do servidor
        }

        if (response.status != PacketIoStatus::Ok || !response.packet){
            return {NetworkSendStatus::SocketError, "", "Falha ao receber resposta do LS!"};
        }

        // Teoricamente é o pacote que o servidor nos enviou,
        // aqui pode ser DATA ou END_TRANSMISSION apenas
        const Packet& packet = *response.packet;
        // Se o ACK se perdeu, confirma o pacote anterior sem copiar os dados de novo
        const auto& addresses = request.getAddresses();
        if (packet.matchesExpected(addresses.receiver_address, addresses.sender_address, last_sequence) &&
            packet.getType() == last_packet_type) {
            if (network.sendPacket(factory.criarACK(last_sequence)) != PacketIoStatus::Ok) {
                return {NetworkSendStatus::SocketError, "", "Falha ao reenviar ACK!"};
            }
            continue;
        }

        if (!packet.matchesExpected(addresses.receiver_address, addresses.sender_address,
                                    nextSequence(last_sequence))) {
            continue;
        }

        if (packet.getType() == PacketType::DATA){
            if (packet.getSize() + content.size() > MAX_LISTING_SIZE){
                return {NetworkSendStatus::ProtocolError, "", "A lista do diretório excede 1 MB"};
            }
            // Traduz os bytes do Data do pacote para string para colocar no conteúdo do ls
            content.append(reinterpret_cast<const char*>(packet.getData().data()), packet.getSize());
        }
        else if (packet.getType() != PacketType::END_TRANSMISSION){
            continue; // Tipo inesperado, aguarda outro pacote
        }

        // END encerra o LS sem ACK; somente DATA precisa de confirmação
        if (packet.getType() == PacketType::END_TRANSMISSION) {
            sequence.after(packet.getSequence());
            return {NetworkSendStatus::Completed, std::move(content), ""};
        }
        if (network.sendPacket(factory.criarACK(packet.getSequence())) != PacketIoStatus::Ok) {
            return {NetworkSendStatus::SocketError, "", "Falha ao enviar ACK!"};
        }
        last_sequence = packet.getSequence();
        last_packet_type = packet.getType();
    }
}


Sequence CommandDispatcher::getSequence() {
    return sequence.take();
}

}  // namespace kcftp
