#include "common/infra/codec/packet_codec.hpp"
#include "common/infra/network/network_status.hpp"
#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/infra/socket/raw_socket.hpp"
#include "common/models/states/app_state.hpp"
#include "common/protocol/packet_factory.hpp"
#include "common/infra/file/file_manager_service.hpp"
#include "server/services/command_service.hpp"
#include "server/services/packet_dispatcher.hpp"

#include <exception>
#include <iostream>
#include <optional>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Uso: " << argv[0] << " <interface>\n";
        return 1;
    }

    try {
        std::string interface_name = argv[1];
        const auto card = kcftp::NetworkStatus::findCard(interface_name);
        if (!card) {
            std::cerr << "Interface não encontrada: " << interface_name << '\n';
            return 1;
        }

        kcftp::AppState state;
        state.set_local_mac_address(card->getMacAddress());
        kcftp::RawSocket socket(interface_name, 8000);
        kcftp::PacketCodec codec;
        kcftp::PacketFactory factory(state);
        kcftp::SyncService sync(state, factory);
        kcftp::NetworkService network(socket, codec);
        // A 4ª tentativa (48 s após a primeira) cobre a retirada e recolocação do cabo no GET
        kcftp::StopAndWaitSender sender(network, 4);
        kcftp::FileManagerService file_manager(&state);
        file_manager.initialize(); // Inicializa a pasta do kcftp
        kcftp::CommandService commands(file_manager, factory, sender, network);
        kcftp::PacketDispatcher dispatcher(network, sync, commands, state);
        std::cout << "Servidor aguardando sincronização em " << interface_name << std::endl;
        dispatcher.listenPacketsLoop();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Erro no servidor: " << error.what() << '\n';
        return 1;
    }
}
