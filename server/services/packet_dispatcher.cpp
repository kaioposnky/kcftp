#include "server/services/packet_dispatcher.hpp"
#include "server/services/command_service.hpp"
#include <chrono>
#include <optional>
#include <thread>

namespace kcftp {

PacketDispatcher::PacketDispatcher(NetworkService& network, SyncService& sync,
                                   CommandService& commands, const AppState& state)
    : network(network), sync(sync), commands(commands), state(state) {}

bool PacketDispatcher::addressed_to_this_host(const Packet& packet) const {
    const auto& receiver = packet.getAddresses().receiver_address;
    return receiver == state.get_local_mac_address() || receiver == BROADCAST_ADDRESS;
}

// Só deixa processar quando veio pacote de verdade e a leitura deu certo.
// Timeout e pacote inválido caem no continue do loop, sem parar a escuta.
bool PacketDispatcher::has_valid_packet(const PacketReceiveResult& result) const {
    return result.status == PacketIoStatus::Ok && result.packet.has_value();
}

// Comando só vale por unicast, com sessão aberta e vindo do cliente do sync.
// Broadcast fica só para o SYNC; comando de outro MAC é ignorado.
bool PacketDispatcher::is_command_for_this_session(const Packet& packet) const {
    return packet.getAddresses().receiver_address == state.get_local_mac_address() &&
           state.is_session_active() &&
           packet.getAddresses().sender_address == state.get_remote_mac_address();
}

// Manda o pacote e devolve só se o envio deu certo.
// Se falhar, o loop continua escutando; o cliente reenvia no timeout dele.
bool PacketDispatcher::send_packet(const Packet& packet) {
    return network.sendPacket(packet) == PacketIoStatus::Ok;
}

void PacketDispatcher::listenPacketsLoop() {
    while (true) {
        // Checa se o socket está aberto, se não, reabre e tenta novamente
        if (!network.isOpen() && !network.reopen()) {
            // Coloquei esse timeout de 100ms porque quando dava erro ficava
            // processando muito rápido e travava meu computador
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        // Pacotes inválidos e timeout não interrompem a escuta
        auto received = network.receivePacket();
        if (!has_valid_packet(received)) continue;

        const Packet& request = *received.packet;
        // Ignorar pacotes que não estão para esse dispositivo
        if (!addressed_to_this_host(request)) continue;

        // Pacote obtido, parece estar OK, agora podemos processar
        if (request.getType() == PacketType::SYNC) {
            const std::optional<Packet> sync_response = sync.processPacket(request);
            // se não tiver nenhum pacote de resposta, ignora
            if (!sync_response.has_value()) continue;

            // enviar resposta de sincronização para o receptor
            if (!send_packet(*sync_response)) continue;
        } else if (request.isCommand()) {
            // check para ver se pacote é dessa máquina
            if (!is_command_for_this_session(request)) continue;
            const CommandResult result = commands.processPacket(request);
            if (!send_packet(result.ack)) continue;
        } else if (request.isControl()) {

        }

//         if (request->getType() != PacketType::SYNC) continue;
//
//         const auto& destination = request->getAddresses().receiver_address;
//         const auto type = static_cast<SyncType>(request->getData()[0]);
//         std::optional<Packet> response;
//         if (type == SyncType::REQUEST && destination == broadcast) {
//             response = sync.processRequest(*request);
//         } else if (type == SyncType::CLOSE && destination == local_address) {
//             response = sync.processClose(*request);
//         }
//         if (!response) continue;
//
//         const auto size = codec.serializePacket(*response, buffer, sizeof(buffer));
//         const auto sent = raw_socket.sendFrame(buffer, size);
//         if (sent.status != SocketStatus::Ok || sent.size != size) {
//             throw std::runtime_error("Erro ao enviar resposta de sincronização");
//         }
    }
}

}  // namespace kcftp
