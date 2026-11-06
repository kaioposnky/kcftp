#include "server/services/packet_dispatcher.hpp"
#include <optional>

namespace kcftp {

PacketDispatcher::PacketDispatcher(NetworkService& network, SyncService& sync)
    : network(network), sync(sync) {}

PacketIoStatus PacketDispatcher::listenPacketsLoop() {
    while (true) {
        // Pacotes inválidos e timeout não interrompem a escuta
        auto received = network.receivePacket();
        if (received.status == PacketIoStatus::Timeout || received.status == PacketIoStatus::InvalidPacket) continue;
        if (received.status != PacketIoStatus::Ok) return received.status;

        const Packet& request = *received.packet;
        // Pacote obtido, parece estar OK, agora podemos processar
        if (request.getType() == PacketType::SYNC) {
            const std::optional<Packet> sync_response = sync.processPacket(request);
            // se não tiver nenhum pacote de resposta, ignora
            if (!sync_response.has_value()) continue;

            // enviar resposta de sincronização para o receptor
            const auto status = network.sendPacket(*sync_response);
            if (status != PacketIoStatus::Ok) return status;
        } else if (request.isCommand()) {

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
