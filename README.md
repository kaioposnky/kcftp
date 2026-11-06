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

## Pendências

- [ ] Completar o controle para-e-espera.
- [ ] Definir e implementar a sequência dos pacotes.
- [ ] Definir a máquina de estados da transferência.
- [ ] Definir as respostas dos comandos, incluindo o formato da resposta de `LS`.
- [ ] Implementar a interface visual do cliente.

`PacketFactory` recebe uma referência ao `AppState` e usa os MACs local e remoto
armazenados nele para montar pacotes. Configure os dois endereços antes do envio;
o estado deve existir enquanto a fábrica for utilizada.

## Fluxo de recebimento — rascunho

```mermaid
flowchart TD
    A[Receber quadro Ethernet] --> B[Desserializar pacote]
    B --> C{Tamanho, CRC, tipo e endereços válidos?}
    C -- Não --> D[Descartar pacote]
    D --> E[NACK se for possível identificar a origem]
    C -- Sim --> F[Checar sequência]
    F --> G{Pacote esperado ou retransmissão?}
    G -- Duplicado já aceito --> H[ACK novamente; não reprocessar]
    G -- Fora da sequência --> I[NACK; aguardar pacote esperado]
    G -- Esperado --> J[Registrar aceitação]
    J --> K[Enviar ACK]
    K --> L{Tipo de pacote}
    L -- Comando --> M[Executar comando]
    L -- DATA --> N[Acrescentar dados ao buffer]
    M --> O{Operação concluída?}
    N --> O
    O -- Não --> P[Aguardar próximo pacote]
    O -- Sim --> Q[Responder OK ou ERROR]
```

Sequência, duplicatas e momento exato do ACK ainda dependem da implementação do para-e-espera. ACK confirma aceitação do pacote; `OK`/`ERROR` informa o resultado da operação.


## Fluxo de envio — rascunho

```mermaid
flowchart TD
    A[Cliente envia GET, PUT, LS ou CD] --> B[Servidor valida e confirma pacote]
    B --> C{Comando}
    C -- GET --> D[Servidor envia arquivo]
    C -- PUT --> E[Cliente envia arquivo]
    C -- LS --> F[Servidor prepara listagem]
    C -- CD --> G[Servidor altera diretório remoto]
    D --> H[START_TRANSMISSION, DATA, END_TRANSMISSION]
    E --> H
    H --> I[ACK por pacote; para-e-espera]
    F --> J[Resposta do comando]
    G --> J
    I --> J
    J --> K[Cliente recebe resultado: OK ou ERROR]
```

Retransmissão por NACK/timeout faz parte do para-e-espera ainda em implementação. Formato das respostas, especialmente `LS`, e estados da transferência ainda pendentes.

## Comando CD — decisões de projeto

- O `Data` do pacote `CD` contém diretamente o caminho codificado em UTF-8, sem o texto `cd ` nem terminador nulo. `Size` informa o número de bytes válidos; padding não faz parte do caminho.
- O caminho deve caber em `Data` (até 117 bytes). Em UTF-8, caracteres podem ocupar mais de um byte.
- Caminhos relativos são interpretados a partir do diretório atual. Cada aplicação mantém seu diretório atual no estado, inclusive para operações locais.
- A navegação fica limitada a uma pasta raiz permitida. A implementação deve impedir a saída dessa raiz, inclusive por `..` ou links simbólicos.
- A raiz padrão é `~/kcftp`, no diretório pessoal do usuário que executa a aplicação; o caminho pode ser configurado por argumento.
- `FileManagerService::initialize()` cria `~/kcftp` se necessário e guarda a raiz canônica e o diretório atual no `AppState`; falhas são comunicadas por exceção. A chamada na inicialização da aplicação e a configuração por argumento ainda faltam.
- `FileManagerService::set_current_path()` resolve o caminho e verifica se é um diretório dentro da raiz antes de atualizar o estado. Essa verificação não impede uma troca concorrente de links entre a validação e o uso posterior.
- O processamento do pacote `CD` está implementado no `CommandService`; o contrato de resposta está na seção seguinte.

## Contrato de resposta dos comandos

- O comando **não** é confirmado com `ACK`: a própria resposta (`OK`/`ERROR`) já indica que o servidor recebeu e processou. Não existe ACK de resposta — ACK-de-ACK não termina.
- `NACK` é da camada de transmissão: quadro corrompido ou fora de ordem, pedindo retransmissão. O processamento do comando nunca gera `NACK`.
- `ERROR` é erro de processamento, com mensagem em `Data`: diretório inexistente, caminho fora da raiz, payload inválido etc.
- A resposta usa a **mesma sequência do pedido**. Isso não está especificado no enunciado; foi adotado para casar pedido e resposta sem precisar de `+1`.
- `CD` válido responde `OK`; falha responde `ERROR`. Não há `ACK` antes da resposta.
- Payload do `CD`: caminho em UTF-8, sem terminador nulo, `Size` entre 1 e 117 bytes. Caminho maior que 117 bytes é recusado com `ERROR`.

## Interface do cliente

Definir a interação no terminal e a execução dos comandos remotos.


Funcionalidades para o futuro:

  - Criar lock de arquivo quando for fazer operações

  
