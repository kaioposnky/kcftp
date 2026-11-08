#pragma once

#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/protocol/packet_factory.hpp"

#include <string>

namespace kcftp {

class CommandDispatcher {
public:
    CommandDispatcher(PacketFactory& factory, StopAndWaitSender& sender, Sequence sequence);

    // Monta e envia o CD para o servidor da sessão
    NetworkSendResponse changeDirectory(const std::string& path);
    Sequence nextSequenceValue() const;

private:
    PacketFactory& factory;
    StopAndWaitSender& sender;
    Sequence sequence;
};

}  // namespace kcftp
