#include "client/controller/file_controller.hpp"
#include "client/services/command_dispatcher.hpp"
#include "client/services/sync_service.hpp"
#include "client/view/terminal_user_interface.hpp"
#include "common/infra/codec/packet_codec.hpp"
#include "common/infra/file/file_manager_service.hpp"
#include "common/infra/network/network_service.hpp"
#include "common/infra/network/network_status.hpp"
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
        // Busca o MAC do dispositivo pela interface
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
        kcftp::NetworkService network(socket, codec);
        kcftp::ClientSyncService sync(state, factory);
        // Só abre o terminal e libera as interações depois que um servidor aceitar a sessão
        std::cout << "Procurando servidor em " << interface_name << "..." << std::endl;
        const auto result = sync.synchronize(network, 0, 3); // sequencia = 0 (primeiro request) e 3 de max tentativas
        if (result != kcftp::SyncOperationResult::Completed) {
            std::cerr << "Falha na descoberta: " << kcftp::describeSyncOperationResult(result) << '\n';
            return 1;
        }

        std::cout << "Sincronização concluída.\n";
        kcftp::StopAndWaitSender sender(network, 3);
        kcftp::CommandDispatcher dispatcher(state, factory, sender, network, 1);
        kcftp::AppState local_state;
        kcftp::FileManagerService local_files(&local_state);
        local_files.initialize();
        kcftp::FileController controller(dispatcher, local_files);
        kcftp::TerminalUserInterface ui(controller);
        ui.run(); // Rodar TUI

        // Pede ao servidor para liberar a sessão ao sair do terminal
        if (sync.finish(network, dispatcher.getSequence(), 3) != kcftp::SyncOperationResult::Completed) {
            std::cerr << "Não foi possível confirmar o encerramento da sessão.\n";
            return 1;
        }
        std::cout << "Sessão encerrada.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Erro no cliente: " << error.what() << '\n';
        return 1;
    }
}
