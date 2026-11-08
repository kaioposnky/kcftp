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

- [ ] Implementar `handleGet` e `resolve_file_path` (stream de GET).
- [ ] Retransmitir o pedido de `LS`/`GET` repetido enquanto um stream está em andamento e rejeitar ACK fora da sequência esperada (guardar o pedido que originou o stream).
- [ ] Implementar `PUT`: receber `START`/`DATA`/`END`, gravar e deduplicar por sequência.
- [ ] Implementar a interface visual do cliente e o envio/ACK dos comandos.
- [ ] Adicionar alvo do servidor no CMake (hoje `server/` não entra no build).
- [ ] Definir o comportamento de inicialização quando o socket raw não abre.
- [ ] Corrigir a paridade vertical de 32 bits: incluir todos os bytes de dados e comparar os 32 bits calculados com os recebidos; confirmar no protocolo definido em sala quais campos devem ser protegidos.

`PacketFactory` recebe uma referência ao `AppState` e usa os MACs local e remoto
armazenados nele para montar pacotes. Configure os dois endereços antes do envio;
o estado deve existir enquanto a fábrica for utilizada.

## Inicialização do cliente

O cliente recebe o nome da interface como argumento e busca um servidor por `SYNC` em broadcast antes de iniciar o terminal. Ele faz até três envios, com prazo por tentativa igual ao timeout da rede multiplicado pelo número da tentativa; respostas `BUSY` não encerram a espera. Se nenhum servidor aceitar, ou houver erro de rede, o programa encerra.

Ao sair normalmente do terminal, o cliente envia `CLOSE` e aguarda `CLOSED`, com até três tentativas. Sem confirmação, informa a falha; uma queda abrupta ainda pode deixar o servidor ocupado. A descoberta, o `CD` e o encerramento foram verificados com interfaces virtuais; o teste com placas físicas permanece pendente.

O servidor mostra o MAC do cliente quando aceita ou encerra uma sessão; retransmissões do mesmo pedido não geram nova mensagem.
O dispatcher também mostra o tipo e a sequência de cada comando aceito da sessão e, quando há resposta direta, informa seu tipo e se o envio teve sucesso. A transmissão de `LS` não é uma resposta direta nesse dispatcher.

Se mais de um servidor aceitar o broadcast, o cliente escolhe o primeiro, mas os demais ainda podem ficar reservados. A liberação dessas reservas depende de uma decisão de protocolo.

O `CommandDispatcher` do cliente coordena o `CD`: cria o pacote pela fábrica e usa o para-e-espera. O controller mostra o resultado, inclusive a mensagem de `ERROR` recebida do servidor. `GET` e `PUT` do terminal ainda não estão integrados.

## LS no cliente

O `listDirectory()` usa o para-e-espera para enviar e retransmitir o pedido `LS`, aguardando `ERROR` ou `START_TRANSMISSION`. Depois recebe `DATA` e `END_TRANSMISSION`; cada pacote aceito é confirmado com `ACK` da sua própria sequência. Os `Size` bytes válidos de cada `DATA` são juntados num buffer de até 1 MiB; `Completed` significa que a listagem inteira foi recebida e o ACK do `END` foi enviado.

- Pacote repetido (ACK perdido): é confirmado de novo e seus bytes não são acrescentados outra vez.
- Pacote inválido: descartado sem usar os dados. Como sua origem não é confiável, o cliente aguarda a retransmissão do servidor em vez de enviar `NACK`.
- Servidor sem resposta ou transmissão interrompida: `Timeout`, sem devolver listagem parcial. A espera por pacote é de três vezes o timeout da rede, cobrindo as retransmissões do servidor.
- Diretório vazio: o servidor envia um `DATA` de tamanho 0 e o terminal mostra "Diretório remoto vazio.".
- Se o ACK do `END` se perder, o cliente já terá encerrado a recepção e não confirmará a retransmissão; essa recuperação ainda está pendente.

O cliente e o servidor usam `FileManagerService` em `common/`, cada um com seu próprio estado e raiz `~/kcftp`. No cliente, `lls` lista e `lcd` altera o diretório local. O prompt mostra `L:` para o caminho local e `R:` para o remoto; ambos começam em `~/kcftp`.

O caminho remoto exibido é calculado a partir dos comandos `cd` aceitos, não do caminho canônico do servidor. Links simbólicos podem fazer essa indicação divergir; se um caminho absoluto for aceito, `R:` passa a `indisponível`. Caminhos locais e remotos não são sincronizados entre máquinas.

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
- No para-e-espera unicast, a resposta também precisa vir do destinatário do pacote enviado e ser endereçada ao remetente; respostas de outros endereços são ignoradas.
- `CD` válido responde `OK`; falha responde `ERROR`. Não há `ACK` antes da resposta.
- Payload do `CD`: caminho em UTF-8, sem terminador nulo, `Size` entre 1 e 117 bytes. Caminho maior que 117 bytes é recusado com `ERROR`.

## Fluxo multi-pacote (GET/LS)

O `CommandService` obtém a listagem do `LS` e passa o conteúdo e a sequência inicial para `sendData()`, que envia os pacotes usando o `StopAndWaitSender`. O `GET` ainda não está ligado e o cliente que consome o stream ainda não existe.

```text
Cliente  -> LS                   (seq s)
Servidor -> START_TRANSMISSION   (seq s)      ou ERROR
Cliente  -> ACK                  (seq s)
Servidor -> DATA                 (seq s+1)    ; Cliente -> ACK (s+1)
...
Servidor -> END_TRANSMISSION     (seq s+n)    ; Cliente -> ACK (s+n)
```

- `START`/`DATA`/`END` são confirmados com `ACK`; `ACK`/`NACK`/`OK`/`ERROR` são terminais. No `StopAndWaitSender`, `ACK` e `OK` (mesma sequência) encerram a espera com sucesso (`Acknowledged`/`Completed`) e `ERROR` encerra com `RemoteError`.
- Enquanto o `LS` está sendo enviado, o dispatcher aguarda a conclusão do comando e só o para-e-espera lê o socket. Se um pacote não for confirmado após as tentativas, o envio é interrompido.
- Falta `handleGet` (valida nome, abre o arquivo e devolve `START`) e `FileManagerService::resolve_file_path` (resolve o caminho e confina na raiz).
- `LS` usa a listagem em memória: um nome por linha, fatiada em `DATA` de até 117 bytes. O cliente ainda precisa juntar os bytes antes de interpretar o texto; o buffer combinado proposto começa em 256 bytes, dobra e tem teto de 1 MiB. Diretório vazio envia `START`, um `DATA` de tamanho 0 e `END`.
- `PUT` é o inverso: `OK` ao comando, cliente manda `START`/`DATA`/`END`, servidor confirma cada um com `ACK` e responde `OK`/`ERROR` no fim; precisa deduplicar por sequência para não gravar duas vezes.

## Interface do cliente

Definir a interação no terminal e a execução dos comandos remotos.


Funcionalidades para o futuro:

  - Criar lock de arquivo quando for fazer operações

  
