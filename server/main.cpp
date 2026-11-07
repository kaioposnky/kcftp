#include "common/infra/codec/packet_codec.hpp"
#include "common/infra/network/network_status.hpp"
#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/infra/socket/raw_socket.hpp"
#include "common/models/states/app_state.hpp"
#include "common/protocol/packet_factory.hpp"
#include "server/infra/file/file_manager_service.hpp"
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
        std::optional<kcftp::Address> local_mac;
        for (const auto& card : kcftp::NetworkStatus::allCards()) {
            if (card.getNetworkCardName() == interface_name) {
                local_mac = card.getMacAddress();
                break;
            }
        }
        if (!local_mac) {
            std::cerr << "Interface não encontrada: " << interface_name << '\n';
            return 1;
        }

        kcftp::AppState state;
        state.set_local_mac_address(*local_mac);
        kcftp::RawSocket socket(interface_name);
        kcftp::PacketCodec codec;
        kcftp::PacketFactory factory(state);
        kcftp::SyncService sync(state, factory);
        kcftp::NetworkService network(socket, codec);
        kcftp::StopAndWaitSender sender(network, 3);
        kcftp::FileManagerService file_manager(&state);
        file_manager.initialize(); // Inicializa a pasta do kcftp
        kcftp::CommandService commands(file_manager, factory, sender);
        kcftp::PacketDispatcher dispatcher(network, sync, commands, state);
        std::cout << "Servidor aguardando sincronização em " << interface_name << std::endl;
        dispatcher.listenPacketsLoop();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Erro no servidor: " << error.what() << '\n';
        return 1;
    }
}
