# projeto1

Arquitetura do projeto (UFPR — Redes de Computadores, projeto 1).

## Direção de dependência

Camadas com dependência única, sempre para dentro:

```
models ← infra ← services ← main
```

Nada importa para cima; `models` não depende de nada.

## Organização de pastas

```
common/       # código compartilhado entre server e client
  protocol/   # formato da mensagem trocada na rede
  infra/      # sockets e utilitários de I/O usados pelos dois apps, logger
server/       # código do servidor
  main.cpp    # fino: lê argv, monta infra + services, roda o loop de recebimento
  models/     # structs do domínio do servidor, sem I/O
  infra/      # acesso ao sistema de arquivos, relógio
  services/   # roteamento de comandos
client/       # código do cliente
  main.cpp    # fino: lê argv, monta infra + services, roda o loop de interação
  models/     # structs do estado do cliente, sem I/O
  infra/      # wrapper de socket, I/O de terminal
  services/   # envio de comando → espera resposta
```

## Contrato de cada pasta

1. `protocol/` — apenas dados + (de)serialização para o formato da rede: é onde
   o pacote mora. Sem socket, sem arquivo, sem `cout`.
   `models/` — opcional, só quando existir estado de domínio que não é o pacote.
   Não é um segundo lugar para guardar o pacote nem o codec.
2. `infra/` — tudo que toca o mundo externo: sockets, arquivos, relógio,
   terminal. Conhece `models`.
3. `services/` — a lógica de verdade: validação, regras, orquestração.
   Recebe models + infra e devolve respostas. Sem loops crus de
   `recv`/`send` (isso é papel da infra).
4. `main.cpp` — só composição. Se passar de ~50 linhas, algo vazou para ele.

VALIDACAO CRC


VER COMO SELECIONAR PLACA DE REDE


PIPELINE RECEBIMENTO E PROCESSAMENTO DE PACOTES
  -> RECEBE BUFFER PARA COLOCAR OS DADOS DO PAYLOAD DOS PACOTES
  -> CRIAR FILA DE ORDEM DE SEQUÊNCIA (usar endereço dela)
  -> DEFINIR COMO FAZER LEITURA DE PACOTES
    -> SUBPROCESS, LOOP INFINITO COM FILA
    -> FUNÇÃO PARA LEITURA DE DADOS NA REDE DE FORMA CONTÍNUA
  -> DESSERIALIZAÇÃO DOS BYTES DO PACOTE
  -> VALIDAÇÕES BÁSICAS DO PACOTE (na classe do pacote, quase pronta essa parte :) )
    -> VALIDAR START_MARK
    -> VALIDAR TAMANHO
    -> VALIDAR CRC
    -> VALIDAR TIPO
    -> VALIDAR ENDEREÇOS
  -> SE TODAS AS VALIDAÇÕES PASSAREM
    -> SEGUE O FLUXO (o ACK sai no fim, depois de validar a sequência; evita dois ACKs para o mesmo pacote)
  -> SE NÃO PASSAR NAS VALIDAÇÕES
    -> DESCARTA E VOLTA PARA A LEITURA, NÃO CONTINUA O FLUXO
    -> ENVIA NACK PARA DIZER QUE O PACOTE NÃO É VÁLIDO (só se der para identificar o destino; se o pacote está todo corrompido, o emissor recupera no timeout)
  -> CHECA SE PACOTE JÁ FOI ACEITO (seria duplicado: olhar o último aceito/registro de sequência, não só a fila — depois que o pacote sai da fila ele não pode contar como novo)
    -> SE JÁ FOI ACEITO, RESPONDE ACK DE NOVO E DESCARTA SEM EXECUTAR/GRAVAR DUAS VEZES
  -> SINCRONIZAR PREÂMBULO (no fio ele serve para achar o começo do quadro; reconhecer o campo no software não é acertar o relógio das máquinas, isso é da camada física — padrão exigido ainda a confirmar)
  -> CHECAR SE O PACOTE JÁ ESTÁ NA FILA
  -> GUARDAR PACOTES QUE CHEGAM EM UMA FILA COM JANELA DESLIZANTE PARA FLUXOS SEGUINTES
  -> FLUXO DE VALIDAÇÃO DOS PACOTES VIA CRC EM BATCH de N pacotes (seria bom tirar essa dúvida com o professor)
    -> IMPLEMENTAR PARIDADE VERTICAL PAR PARA O CRC, RECEBE N BYTES DE CRC DE N PACOTES EM BATCH COM JANELA DESLIZANTE
    -> SE O CRC NÃO FOR VÁLIDO
      -> DESCARTA O PACOTE
      -> ENVIA NACK PARA DIZER QUE O PACOTE NÃO É VÁLIDO
  -> GUARDAR PACOTES NUMA FILA DE ORDEM DE SEQUÊNCIA
  -> FLUXO DE VALIDAÇÃO DA SEQUENCIALIZAÇÃO DO PACOTE
    -> CHECAR SE O PACOTE ATUAL É O PRÓXIMO NA FILA DE SEQUÊNCIA
      -> SE SIM, COLOCA ELE NA FILA DE SEQUÊNCIA E RETIRA O PRÓXIMO PACOTE DA FILA COM JANELA DESLIZANTE E CHECA
      -> SE NÃO, GUARDA O PACOTE FORA DE ORDEM NA FILA COM JANELA DESLIZANTE E PEDE A ESPERADA COM NACK (não entrega e não avança a esperada)
  -> REGISTRA A SEQUÊNCIA ACEITA ANTES DE MANDAR O ACK (ACK só depois de já saber que o pacote é único)
  -> ENVIA ACK PARA DIZER QUE O PACOTE FOI RECEBIDO E VALIDADO
  -> SE PACOTE.EXPECTSDATA()
    -> ESCREVER DATA NO BUFFER
  -> CHECA SE O PACOTE É DO TIPO END_TRANSMISSION
    -> SE SIM, RETORNA O TAMANHO DE TUDO QUE FOI ESCRITO NO BUFFER 
  -> ACK AQUI QUER DIZER "PACOTE ACEITO"; OK (3) QUER DIZER "OPERAÇÃO CONCLUÍDA" — NÃO SÃO A MESMA COISA
  -> AQUI VIRIA A REGRA DE NEGÓCIO DE CADA UM DOS TIPOS QUE O PACOTE CARREGA
    -> PACKETRECEIVERHANDLER CUIDA DO QUE IRÁ ACONTECER A PARTIR DAQUI
  -> FIM

PIPELINE ENVIO DE PACOTES
  -> BASE DE ENVIO DOS PACOTES:
    -> AGORA PRECISAMOS LIDAR COM O COMPORTAMENTO DE CADA UM DOS COMANDOS
      -> TOMADA DE DECISÃO DO PACKETTRANSMITTERHANDLER (quem define as regras para cada tipo de pacote)
      -> **AQUI VIRIA A REGRA DE NEGÓCIO DE CADA UM DOS TIPOS QUE O PACOTE CARREGA ABAIXO ESTÁ UM EXEMPLO DO QUE PODE SER FEITO, NÃO QUE ISSO IRÁ PARA A VERSÃO FINAL**
        -> BLOCO TRY CATCH
          -> TRY
            -> CRIA UM BUFFER PARA O PAYLOAD (campo dados)
            -> SWITCH PACKET.TYPE (esse switch provavelmente viria numa função junto com a espera do ack e tratamento de erro do nack)
              -> CASE GET:
                -> MONTAR PACOTE VIA PACKETBUILDER E ENVIAR PACOTE DO TIPO GET (8) PARA DESTINO
                -> QUEM MANDA OS DADOS É O DESTINO (nós recebemos e gravamos)
              -> CASE PUT:
                -> MONTAR PACOTE VIA PACKETBUILDER E ENVIAR PACOTE DO TIPO PUT (9) PARA DESTINO
                -> QUEM MANDA OS DADOS SOMOS NÓS (destino recebe e grava)
              -> CASE CD:
                -> MONTAR PACOTE VIA PACKETBUILDER E ENVIAR PACOTE DO TIPO CD (7) PARA DESTINO
                -> DESTINO SÓ RESPONDE OK (3) OU ERROR (2): não entra no loop de DATA
              -> CASE LS:
                -> MONTAR PACOTE VIA PACKETBUILDER E ENVIAR PACOTE DO TIPO LS (6) PARA DESTINO
                -> DESTINO DEVOLVE A LISTAGEM (formato do texto ainda a definir)
            -> ESPERA RECEBER PACOTE DO TIPO ACK (0) DO DESTINO (só podemos iniciar transmissão de dados após destino mandar um ack)
            -> ESSE ACK SÓ DIZ QUE O DESTINO ACEITOU O PACOTE; O RESULTADO DO COMANDO VEM DEPOIS EM OK (3) OU ERROR (2)
            **A PARTIR DAQUI, PRECISAMOS DE UMA FUNÇÃO QUE PEGUE UM PACOTE, ENVIE, ESPERA O ACK E JÁ LIDA COM NACK E ERROR, TODA VEZ QUE PRECISARMOS USAR ESSA FUNÇÃO VOU DEIXAR UM "`'`" do lado**
            -> TRATAMENTO DE PACOTES
              -> SE RECEBER ACK (0), PROSSEGUIR
              -> SE RECEBER NACK (1), REENVIA O MESMO PACOTE (MESMA SEQUÊNCIA) ATÉ O LIMITE DE TENTATIVAS, EM VEZ DE RECURSÃO SEM FIM
              -> SE RECEBER ERRO (2), IRÁ SAIR DO BLOCO TRY E IR PARA O BLOCO CATCH
            -> AGORA QUE O DESTINO SABE QUAL O COMANDO, PODEMOS INICIAR O LOOP DE TRANSMISSAO DE DADOS
            -> MONTAR PACOTE VIA PACKETBUILDER E ENVIAR PACOTE DO TIPO START_TRANSMISSION (4) PARA DESTINO '
            -> LOOP PARA TRANSMITIR OS PACOTES DO TIPO DATA (10)
              -> CURSOR PARA LER DADOS DO BUFFER DE PAYLOAD
              -> SÓ AVANÇA O CURSOR DEPOIS DO ACK DAQUELE TRECHO (em NACK/timeout, reenvia o mesmo trecho)
              -> CHECA SE O CURSOR CHEGOU NO FINAL DO BUFFER DE PAYLOAD
                -> SE SIM, ENVIAR PACOTE DO TIPO END_TRANSMISSION (5) PARA DESTINO ' ESPERA O ACK DE VOLTA' E RETORNA 
              -> SE NÃO, MONTAR PACOTE VIA PACKETBUILDER E ENVIAR PACOTE DO TIPO DATA (10) PARA DESTINO '
            -> SE RECEBER PACOTE DO TIPO OK (3), FIM DA TRANSMISSÃO
            -> OK/ERROR SÃO A CONCLUSÃO DA OPERAÇÃO (o END_TRANSMISSION espera um dos dois); se o OK não chegar no prazo, não dá para afirmar que deu certo
            -> EM QUALQUER FALHA: AVISAR O CHAMADOR E DECIDIR O QUE FAZER COM O ARQUIVO PARCIAL
            -> LIMPA O BUFFER DE PAYLOAD
          -> CATCH ERRO
            -> **AQUI VIRIA A LÓGICA DE VERIFICAÇÃO DE ERRO** 
              -> SE RECEBER UM "ERROR" (2)
                -> ERROR QUER DIZER QUE MENSAGEM CHEGOU E O DESTINO NÃO CONSEGUIU EXECUTAR (não é o mesmo que "pacote destruído"; isso o timeout/NACK pega)
                -> JOGAMOS TUDO FORA E INICIAMOS NOVAMENTE, MAS O DESTINO TAMBÉM PRECISA ABANDONAR O ESTADO PARCIAL DA OPERAÇÃO
                -> CHAMAR RECURSIVAMENTE ESSE BLOCO TRY CATCH 
      

CONTROLE DE FLUXO PARA-E-ESPERA
  -> LÓGICA DE ENVIO DE PACOTES
    -> VER QUAIS AS INFORMAÇÕES A SEREM ENVIADAS
    -> ESCOLHER OS CAMPOS DO PACOTE
    -> FILA DOS PACOTES NÃO CONFIRMADOS, NA ORDEM DE ENVIO
    -> NO PARA-E-ESPERA SÓ A CABEÇA PODE ESTAR EM TRÂNSITO ESPERANDO ACK
    -> ENVIA A CABEÇA SEM TIRAR DA FILA; GUARDA O PACOTE E A SEQUÊNCIA ATÉ O ACK
    -> ACK DO PACOTE ESPERADO: TIRA A CABEÇA, AVANÇA A SEQUÊNCIA E LIBERA O PRÓXIMO
    -> NACK OU TIMEOUT: REENVIA A MESMA CABEÇA (MESMA SEQUÊNCIA E MESMO CONTEÚDO); NÃO VOLTA PARA PACOTES JÁ CONFIRMADOS
    -> VALE IGUAL PARA OS PACOTES DE COMANDO (GET/PUT/CD/LS), START_TRANSMISSION, DATA E END_TRANSMISSION; O QUE MUDA É O QUE FAZ DEPOIS DO ACK
    -> PENDENTE: COMO AMARRAR ACK/NACK À SEQUÊNCIA, QUAL A SEQUÊNCIA INICIAL E COMO ELA VOLTA DEPOIS DE 15
    -> SE O BATCH DE CRC EXIGIR N > 1 PACOTES ANTES DE CONFIRMAR, PARA-E-ESPERA NÃO FECHA (emissor e receptor esperam um ao outro)
  
  -> LÓGICA DE TIMEOUT DOS PACOTES
    -> ENTRA NA FUNÇÃO QUE PEGA UM PACOTE, ENVIA E ESPERA RESPOSTA (é a função marcada com ')
    -> PRAZO POR TENTATIVA, CONTADO QUANDO O PACOTE SAI (relógio monotônico)
    -> ESTOUROU O PRAZO: REENVIA SE AINDA TEM TENTATIVA; SE ACABARAM, DEVOLVE ERRO PARA O CHAMADOR (NUNCA SUCESSO)
    -> A ESPERA SÓ TERMINA COM RESPOSTA DO PACOTE ESPERADO; PACOTE DE OUTRO DESTINO OU RESPOSTA VELHA NÃO CONFIRMA E NÃO RENOVA O PRAZO
    -> OK (3)/ERROR (2) PODEM CHEGAR ENQUANTO SE ESPERA ACK: GUARDAR O RESULTADO EM VEZ DE PERDER
    -> PENDENTE: VALORES DE PRAZO E NÚMERO DE TENTATIVAS
BUFFER DE LEITURA DE BYTES DO PAYLOAD (campo dados) PARA

LÓGICA COMANDOS DE DISCO
  -> DEFINIR FORMA DE EXECUÇÃO COMANDO
    -> TERMINAL, OS, SUBPROCESS
  -> DEFINIR REGRAS DE EXECUÇÃO PARA CADA COMANDO
    -> QUAIS SERÃO AS FORMAS DE SE OPERAR OS COMANDOS
    -> ARGUMENTOS DO COMANDO, SAÍDAS, TRATAMENTOS DE ERRO
