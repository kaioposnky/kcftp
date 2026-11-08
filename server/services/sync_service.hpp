#pragma once

#include "common/models/states/app_state.hpp"
#include "common/protocol/packet.hpp"
#include "common/protocol/packet_factory.hpp"

#include <optional>

namespace kcftp {

class SyncService {
private:
    AppState& state;
    PacketFactory& factory;
    std::optional<Address> closed_client;
    std::optional<Sequence> closed_sequence;

public:
    explicit SyncService(AppState& state, PacketFactory& factory);

    // Processa um pacote de sincronização, podendo abrir ou fechar
    // a sessão, chama os métodos privados
    std::optional<Packet> processPacket(const Packet& packet);

    // Recebe um pedido SYNC e decide se o cliente pode abrir uma sessão
    // Se o servidor estiver livre, reserva a sessão para o cliente e aceita
    // Se o mesmo cliente pedir novamente, aceita de novo; se for outro, responde ocupado
    // A resposta usa a sequência do pedido e é endereçada a quem o enviou
    // Se não for um SYNC/REQUEST com um byte de dados, retorna nullopt sem mudar a sessão
    std::optional<Packet> processRequest(const Packet& request);

    // Encerra a sessão apenas se o pedido vier do cliente conectado
    // Repete a confirmação se o mesmo pedido chegar novamente
    std::optional<Packet> processClose(const Packet& request);
};

}  // namespace kcftp
