#include "client/services/command_dispatcher.hpp"
#include <cstring>

namespace kcftp {

CommandDispatcher::CommandDispatcher(PacketFactory& factory, StopAndWaitSender& sender, Sequence sequence)
    : factory(factory), sender(sender), sequence(sequence) {}

NetworkSendResponse CommandDispatcher::changeDirectory(const std::string& path) {
    // O caminho precisa caber inteiro no Data do comando
    if (path.empty() || path.size() > Packet::DATA_MAX) {
        return {NetworkSendStatus::ProtocolError, 0, "O caminho deve ter entre 1 e 117 bytes!"};
    }

    Data data{};
    // Copia o caminho no Data
    std::memcpy(data.data(), path.data(), path.size());
    const Packet cd_request = factory.criarCD(sequence, static_cast<Size>(path.size()), data);
    sequence = nextSequence(sequence);
    // Envia o pacote e aguarda a resposta
    return sender.sendAndWaitResponse(cd_request);
}

Sequence CommandDispatcher::nextSequenceValue() const {
    return sequence;
}

}  // namespace kcftp
