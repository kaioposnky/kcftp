#include <arpa/inet.h>
#include <net/ethernet.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <stdlib.h>
#include <stdio.h>

int cria_raw_socket(char *nome_interface_rede)
{
    // Cria arquivo para o socket sem qualquer protocolo
    int soquete = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (soquete == -1)
    {
        fprintf(stderr, "Erro ao criar socket: Verifique se você é root!\n");
        exit(-1);
    }

    int ifindex = if_nametoindex(nome_interface_rede);

    struct sockaddr_ll endereco = {0};
    endereco.sll_family = AF_PACKET;
    endereco.sll_protocol = htons(ETH_P_ALL);
    endereco.sll_ifindex = ifindex;
    // Inicializa socket
    if (bind(soquete, (struct sockaddr *)&endereco, sizeof(endereco)) == -1)
    {
        fprintf(stderr, "Erro ao fazer bind no socket\n");
        exit(-1);
    }

    struct packet_mreq mr = {0};
    mr.mr_ifindex = ifindex;
    mr.mr_type = PACKET_MR_PROMISC;
    // Não joga fora o que identifica como lixo: Modo promíscuo
    if (setsockopt(soquete, SOL_PACKET, PACKET_ADD_MEMBERSHIP, &mr, sizeof(mr)) == -1)
    {
        fprintf(stderr, "Erro ao fazer setsockopt: "
                        "Verifique se a interface de rede foi especificada corretamente.\n");
        exit(-1);
    }

    return soquete;
}

int main()
{
    // 1. Cria o socket apontando para a sua placa de rede
    int sockfd = cria_raw_socket("enp44s0");
    int bytes_enviados;
    char nome[50];

    if (sockfd < 0)
    {
        printf("Erro ao criar o socket! Você rodou como root?\n");
        return 1;
    }

    // 2. Prepara o pacote de teste (mínimo de 64 bytes)
    // Vamos encher de zeros primeiro para limpar o lixo de memória
    char pacote[64] = {0};

    // 3. Preenche o MAC de Destino com Broadcast (0xFF)
    // Isso garante que o switch do roteador não descarte o pacote
    for (int i = 0; i < 6; i++)
    {
        pacote[i] = 0xFF;
    }

    // Os bytes 6 a 11 (MAC de Origem) já estão 0x00 devido à inicialização do vetor.

    // 4. Preenche o Tipo (EtherType) nos bytes 12 e 13
    // 0x0800 indica um pacote de dados comum
    pacote[12] = 0x77;
    pacote[13] = 0x77;
    while (1)
    {
        /* code */

        printf("Digite o que enviar: ");
        fgets(nome, 50, stdin);

        // 5. Escreve a mensagem pulando os 14 bytes iniciais do cabeçalho
        sprintf((char *)&pacote[14], "%s", nome);

        // 3. Envia o pacote direto para a placa de rede
        // send(socket, buffer, tamanho, flags)

        bytes_enviados = send(sockfd, pacote, 64, 0);

        if (bytes_enviados < 0)
        {
            printf("Erro ao enviar o pacote!\n");
        }
        else
        {
            printf("Sucesso! %d bytes injetados no cabo de rede.\n", bytes_enviados);
        }
    }
    return 0;
}