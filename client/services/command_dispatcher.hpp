#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "common/infra/network/network_service.hpp"
#include "common/infra/network/stop_and_wait_sender.hpp"
#include "common/models/states/app_state.hpp"
#include "common/protocol/packet_factory.hpp"

namespace kcftp {
class TransferProgress;


struct ListDirectoryResult {
    NetworkSendStatus status;
    std::string content;
    std::string message;
};

struct DownloadStartResult {
    NetworkSendStatus status;
    std::size_t file_size;
    Sequence last_sequence;
    std::string message;
};

struct DownloadChunkResult {
    NetworkSendStatus status;
    std::size_t bytes_read;
    Sequence last_sequence;
    std::size_t packets_read;
    std::string message;
};

enum class PacketResult { Data,
                          End,
                          Ignored,
                          SocketError };

class CommandDispatcher {
   public:
    CommandDispatcher(AppState& state, PacketFactory& factory, StopAndWaitSender& sender, NetworkService& network, Sequence sequence);

    // Monta e envia o CD para o servidor da sessão
    NetworkSendResponse changeDirectory(const std::string& path);
    // Pede o LS e junta os DATA recebidos até o END; Completed significa listagem inteira
    ListDirectoryResult listDirectory();
    // Inicia GET que baixa um arquivo do servidor
    DownloadStartResult startFileDownload(const std::string& filename);
    // Baixa os arquivos do servidor pelo GET iniciado
    DownloadChunkResult downloadFileChunk(std::vector<std::byte>& buffer, size_t read_amount,
                                          Sequence last_sequence, PacketType& last_packet_type);

    //inicia o PUT enviando o comando e o tamanho do arquivo (aguarda OK de ambos)
    NetworkSendResponse startFileUpload(const std::string& remote_filename, std::size_t file_size);
    //fatia um bloco de bytes em pacotes DATA (até 117 bytes) e aguarda ACK de cada um
    NetworkSendResponse uploadFileBlock(const std::vector<char>& block, TransferProgress& progress);
    //encerra o PUT enviando END_TRANSMISSION e aguardando o ACK final =========== arrumar
    NetworkSendResponse finishFileUpload();

    // Devolve a sequência atual e prepara a próxima
    Sequence getSequence();

   private:
    // Cuida da sequência e encapsula acesso a ela (segurança/ antiburro)
    class SequenceCounter {
       public:
        explicit SequenceCounter(Sequence initial) : value(initial) {}
        Sequence take() {
            const Sequence current = value;
            value = nextSequence(value);
            return current;
        }
        void after(Sequence received) { value = nextSequence(received); }

       private:
        Sequence value;
    };

    // Espera o próximo pacote do servidor da sessão; pacote corrompido volta como InvalidPacket
    PacketReceiveResult waitServerPacket(const Addresses& addresses,
                                        std::size_t timeout_multiplier);
    // Envia o pedido e reenvia se a resposta não vier ou vier inválida
    PacketReceiveResult waitAndRetransmitPacket(const Packet& request);
    // Valida e confirma um pacote recebido do servidor
    PacketResult handleSendPacket(const Addresses& addresses, const Packet& packet,
                              Sequence& last_sequence, PacketType& last_packet_type,
                              bool ack_end);
    ListDirectoryResult receiveData2(const Packet& request, const Packet& start);

    PacketFactory& factory;
    AppState& state;
    StopAndWaitSender& sender;
    NetworkService& network;
    SequenceCounter sequence;
};

}  // namespace kcftp
