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

enum class SocketStatus { Ok, Timeout, Closed, Error };
struct SendResponse { SocketStatus status; std::size_t size; };
struct RecvResponse { SocketStatus status; std::size_t size; Address sender; };

class RawSocket {
    private:
        std::uint16_t timeout_ms;
        int16_t socket;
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
        RawSocket(std::string& network_card_name, std::uint16_t timeout_ms_ = 40000){
            open(network_card_name);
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
            socket = ::socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));

            int16_t ifindex = if_nametoindex(network_card_name.c_str());

            struct sockaddr_ll endereco = {0};
            endereco.sll_family = AF_PACKET;
            endereco.sll_protocol = htons(ETH_P_ALL);
            endereco.sll_ifindex = ifindex;
            // amarra o socket na interface escolhida
            if (bind(socket, (struct sockaddr*) &endereco, sizeof(endereco)) == -1) {
                fprintf(stderr, "Erro ao fazer bind no socket!\n");
                throw std::runtime_error("Socket binding error!");
            }

            struct packet_mreq mr = {0};
            mr.mr_ifindex = ifindex;
            mr.mr_type = PACKET_MR_PROMISC;
            // deixa a placa escutando tudo que passa, mesmo pacote que não é pra ela
            if (setsockopt(socket, SOL_PACKET, PACKET_ADD_MEMBERSHIP, &mr, sizeof(mr)) == -1) {
                fprintf(stderr, "Erro ao fazer setsockopt: "
                    "Verifique se a interface de rede foi especificada corretamente.\n");
                exit(-1);
            }

        }

        /**
        * @brief Fecha o fd e marca o socket como fechado
        */
        void close(){
            ::close(socket);
            socket = -1;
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
        SendResponse sendFrame(const std::byte* framebuf, std::size_t size){
            ssize_t response_size = ::send(socket, framebuf, size, 0); // flag 0, por enquanto não precisa de nenhuma
            if (response_size == -1){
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
        RecvResponse recvFrame(std::byte* framebuf, std::size_t size){
            // tv_usec só vai até 999999, então separa os ms em segundos e micros
            struct timeval timeout_time = { .tv_sec = timeout_ms / 1000,
                                            .tv_usec = (timeout_ms % 1000) * 1000 };
            int16_t socket_output = ::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout_time, sizeof(timeout_time));
            // setsockopt volta 0 se deu certo e -1 se deu erro
            if (socket_output == -1){
                return {SocketStatus::Error, 0, {}};
            }
            // tenta ler até size bytes e joga no framebuf
            ssize_t response_size = ::recv(socket, framebuf, size, 0);
            // -1 pode ser timeout ou erro de verdade, então olha o errno
            if (response_size == -1){
                if (errno == EAGAIN || errno == EWOULDBLOCK){
                    return {SocketStatus::Timeout, 0, {}};
                }
                return {SocketStatus::Error, 0, {}};
            }
            return {SocketStatus::Ok, static_cast<std::size_t>(response_size), {}};
        }
};

}
