#include "server/services/packet_dispatcher.hpp"
#include "server/services/command_service.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <optional>
#include <thread>

namespace kcftp {

// Mostra o MAC do cliente mudanças no estado da sessão
static void printSessionChange(const Address& address, bool connected) {
    std::cout << "[SYNC] Cliente ";
    // Mostra em HEX o MAC do cliente (obirgado stackoverflow)
    for (std::size_t i = 0; i < address.size(); ++i) {
        if (i != 0) std::cout << ':';
        std::cout << std::hex << std::setfill('0') << std::setw(2) << static_cast<unsigned>(address[i]);
    }
    std::cout << std::dec << std::setfill(' ')
              << (connected ? " conectado" : " desconectado") << std::endl;
}

PacketDispatcher::PacketDispatcher(NetworkService& network, SyncService& sync,
                                   CommandService& commands, const AppState& state)
    : network(network), sync(sync), commands(commands), state(state) {}

bool PacketDispatcher::addressed_to_this_host(const Packet& packet) const {
    const auto& receiver = packet.getAddresses().receiver_address;
    return receiver == state.get_local_mac_address() || receiver == BROADCAST_ADDRESS;
}

// Só deixa processar quando veio pacote de verdade e a leitura deu certo
// Timeout e pacote inválido caem no continue do loop, sem parar a escuta
bool PacketDispatcher::has_valid_packet(const PacketReceiveResult& result) const {
    return result.status == PacketIoStatus::Ok && result.packet.has_value();
}

// Comando só por sessão aberta e vindo do cliente sincronizado
bool PacketDispatcher::is_command_for_this_session(const Packet& packet) const {
    return packet.getAddresses().receiver_address == state.get_local_mac_address() &&
           state.is_session_active() &&
           packet.getAddresses().sender_address == state.get_remote_mac_address();
}

// Manda o pacote e devolve o resultado
// Se falhar, ignora e o loop continua, o reenvio do pacote acontece no timeout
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
            const bool session_was_active = state.is_session_active();
            const std::optional<Packet> sync_response = sync.processPacket(request);
            // Mostra mudanças que ocorreram na sessão no terminal
            if (session_was_active != state.is_session_active()) {
                printSessionChange(request.getAddresses().sender_address, state.is_session_active());
            }
            // se não tiver nenhum pacote de resposta, ignora
            if (!sync_response.has_value()) continue;

            // enviar resposta de sincronização para o receptor
            if (!send_packet(*sync_response)) continue;
        } else if (request.isCommand()) {
            // check para ver se pacote é dessa máquina
            if (!is_command_for_this_session(request)) continue;

            // Mostra o comando recebido no terminal
            const char* command = request.commandName();
            std::cout << "[COMANDO] " << command << " recebido (sequência "
                      << static_cast<unsigned>(request.getSequence()) << ")" << std::endl;

            // Processa o comando do pacote
            const std::optional<Packet> response = commands.processPacket(request);

            if (response.has_value()) {
                const bool sent = send_packet(*response);
                const char* type = response->getType() == PacketType::OK ? "OK" :
                                   response->getType() == PacketType::ERROR ? "ERROR" : "outro";
                std::cout << "[COMANDO] " << command << (sent ? " resposta enviada: " : " falha ao enviar resposta: ")
                          << type << std::endl;
            }

        } else if (request.isControl()) {

        }

    }
}

}  // namespace kcftp
