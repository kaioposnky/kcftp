#pragma once

#include "common/protocol/packet.hpp"
#include <asm-generic/socket.h>
#include <bits/types/struct_timeval.h>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <string>
#include <arpa/inet.h>
#include <net/ethernet.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <stdexcept>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

namespace kcftp{

enum class SocketStatus {
    Ok,      // Envio ou recebimento do frame deu certo
    Timeout, // Tempo de espera do recebimento acabou sem chegar frame
    Error,   // Erro no socket que não dá para repetir nessa chamada
    Retry    // Interface ou fila indisponível por enquanto, pode tentar de novo
};
struct SocketSendResponse { SocketStatus status; std::size_t size; };
struct SocketRecvResponse { SocketStatus status; std::size_t size; Address sender; };

class RawSocket {
    private:
        std::uint32_t timeout_ms;
        int16_t socket = -1;
        bool socket_open = false;
        std::string interface_name;

        // erros que impedem o socket de prosseguir (precisa tratar eles)
        static bool is_fatal_socket_error(int error_code) {
            return error_code == EBADF || error_code == ENOTSOCK ||
                   error_code == ENOTCONN || error_code == ENODEV;
        }
    public:
        /**
        * @brief Abre o socket raw na placa fornecida
        *
        * Cria o socket, faz o bind na interface e deixa a placa escutando
        * todos os pacotes que passam por ela, até os que não são pra ela.
        *
        * @param network_card_name Nome da interface de rede (ex: "eth0")
        * @param timeout_ms_ Quanto tempo o recv espera, em milissegundos (padrão 40000)
        * @throws std::runtime_error se o bind der errado
        */
       //MUDEI O TIMEOUT KAIO, 40s ME QUEBROU INTEIRO
        RawSocket(std::string& network_card_name, std::uint32_t timeout_ms_ = 500){
            interface_name = network_card_name;
            open(interface_name);
            timeout_ms = timeout_ms_;
        }

        /**
        * @brief Fecha o socket quando o objeto é destruído
        */
        ~RawSocket(){
            close();
        }

        /**
        * @brief Cria o socket raw, faz o bind na placa e deixa ela escutando tudo
        *
        * @param network_card_name Nome da interface de rede (ex: "eth0")
        * @throws std::runtime_error se o bind der errado
        */
        void open(std::string& network_card_name){
            socket = ::socket(AF_PACKET, SOCK_RAW, htons(Packet::ETHER_TYPE));
            if (socket < 0) {
                throw std::runtime_error("Falha ao criar socket raw");
            }

            int16_t ifindex = if_nametoindex(network_card_name.c_str());
            if (ifindex == 0) {
                close();
                throw std::runtime_error("Interface de rede não encontrada");
            }

            struct sockaddr_ll endereco{};
            endereco.sll_family = AF_PACKET;
            endereco.sll_protocol = htons(Packet::ETHER_TYPE);
            endereco.sll_ifindex = ifindex;
            // amarra o socket na interface escolhida
            if (bind(socket, (struct sockaddr*) &endereco, sizeof(endereco)) == -1) {
                fprintf(stderr, "Erro ao fazer bind no socket!\n");
                close();
                throw std::runtime_error("Socket binding error!");
            }

            socket_open = true;
        }

        /**
        * @brief Fecha o fd e marca o socket como fechado
        */
        void close(){
            if (socket >= 0) ::close(socket);
            socket = -1;
            socket_open = false;
        }

        /**
        * @brief Fecha e abre o socket de novo na mesma interface
        *
        * @return true se conseguiu reabrir, false se falhou
        */
        bool reopen(){
            close();
            try {
                open(interface_name);
            } catch (const std::exception&) {
                return false;
            }
            return true;
        }

        /**
        * @brief Manda um frame Ethernet inteiro pela placa
        *
        * Aqui cada chamada manda 1 frame só, não divide em pedaços
        *
        * @param framebuf Buffer com o frame já montado (MACs + cabeçalho + dados)
        * @param size Tamanho do frame em bytes
        * @return SendResponse com status Ok e quantos bytes foram enviados,
        * ou status Error e 0 se deu ruim
        */
        SocketSendResponse sendFrame(const std::byte* framebuf, std::size_t size){
            ssize_t response_size = ::send(socket, framebuf, size, 0); // flag 0, por enquanto não precisa de nenhuma
            if (response_size == -1){
                // ENETDOWN quer dizer que a interface está DOWN
                if (errno == ENETDOWN || errno == ENOBUFS) return {SocketStatus::Retry, 0};
                if (is_fatal_socket_error(errno)) socket_open = false;
                return {SocketStatus::Error, 0};
            }
            return {SocketStatus::Ok, static_cast<std::size_t>(response_size)};
        }

        /**
        * @brief Recebe um frame, esperando no máximo timeout_ms
        *
        * Antes de cada recv configura o timeout. Se o tempo
        * acabar, o recv volta -1 com errno EAGAIN/EWOULDBLOCK e retorna
        * status Timeout e não Error
        *
        * @param framebuf Buffer onde o frame vai ser escrito
        * @param size Tamanho do buffer
        * @return RecvResponse com status Ok e quantos bytes chegaram,
        * status Timeout e 0 se o tempo acabou, ou status Error e 0
        */
        SocketRecvResponse recvFrame(std::byte* framebuf, std::size_t size, uint32_t custom_timeout_ms = 0){
            struct timeval timeout_time{};
            const std::uint32_t effective_timeout = custom_timeout_ms == 0 ? timeout_ms : custom_timeout_ms;
            timeout_time.tv_sec = effective_timeout / 1000;
            timeout_time.tv_usec = (effective_timeout % 1000) * 1000;

            int16_t socket_output = ::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout_time, sizeof(timeout_time));
            // setsockopt volta 0 se deu certo e -1 se deu erro
            if (socket_output == -1){
                if (is_fatal_socket_error(errno)) socket_open = false;
                return {SocketStatus::Error, 0, {}};
            }
            // tenta ler até size bytes e joga no framebuf
            ssize_t response_size;
            do {
                response_size = ::recv(socket, framebuf, size, 0);
            } while (response_size == -1 && errno == EINTR);
            // -1 pode ser timeout ou erro de verdade, então olha o errno
            if (response_size == -1){
                // ENETDOWN quer dizer que a interface está DOWN
                if (errno == ENETDOWN) return {SocketStatus::Retry, 0, {}};
                if (errno == EAGAIN || errno == EWOULDBLOCK){
                    return {SocketStatus::Timeout, 0, {}};
                }
                if (is_fatal_socket_error(errno)) socket_open = false;
                return {SocketStatus::Error, 0, {}};
            }
            return {SocketStatus::Ok, static_cast<std::size_t>(response_size), {}};
        }

        /**
         * @brief Retorna o valor de timeout_ms
         *
         * @return Valor de timeout_ms
         */
        uint32_t getTimeoutMs(){
            return timeout_ms;
        }

        /**
         * @brief Retorna se o socket está aberto
         *
         * @return True se o socket está aberto, se não False
         */
        bool is_open(){
            return socket_open;
        }
};

}
