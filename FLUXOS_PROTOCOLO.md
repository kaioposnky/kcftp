# Fluxos do protocolo kcftp

Diagramas baseados no código atual e nas decisões do projeto. **Implementado** descreve o código; **em andamento** e **proposta** não são fluxos concluídos. O protocolo definido em sala prevalece.

## Pacote

```mermaid
flowchart LR
    A[MAC destino<br/>6 bytes] --> B[MAC origem<br/>6 bytes]
    B --> C[EtherType<br/>2 bytes]
    C --> D[Sequência e tipo<br/>4 bits cada]
    D --> E[Size<br/>2 bytes]
    E --> F[Data<br/>até 117 bytes]
    F --> G[Paridade<br/>4 bytes]
```

- `Size` conta bytes válidos; dados menores que 45 bytes recebem padding. UTF-8 pode usar mais de um byte por caractere.
- Sequência: **0 a 15**, voltando a 0. `ACK` usa a sequência do pacote confirmado.
- O enunciado exige paridade vertical de 32 bits. O código calcula e compara 32 bits sobre os bytes válidos de `Data`; falta confirmar no material de sala se outros campos também são protegidos.
- O enunciado exige mensagens de 64 a 128 bytes; a relação dos limites com o quadro serializado ainda precisa ser conferida.
## Regra base definida para os fluxos

- Comando → `START_TRANSMISSION` → `OK` → cada `DATA` com seu `ACK` → `END_TRANSMISSION` → `ACK` obrigatório.
- Nos diagramas abaixo, o comportamento implementado permanece identificado como tal. Os fluxos que ainda não seguem essa regra precisam ser adequados; a direção dos pacotes de cada comando e os detalhes ainda não definidos devem ser alinhados antes da implementação.
- `LCD` e `LLS` são locais e não trocam pacotes; a aplicação da regra a sincronização, encerramento e comandos sem dados, como `CD`, ainda precisa ser definida sem inventar mensagens.


## Sincronização — implementada

```mermaid
sequenceDiagram
    participant C as Cliente
    participant S as Servidor
    C->>S: SYNC REQUEST (broadcast, seq s)
    alt Servidor livre ou mesmo cliente
        S-->>C: SYNC ACCEPTED (unicast, seq s)
        Note over C,S: Guardam o MAC remoto e ativam a sessão
    else Ocupado por outro cliente
        S-->>C: SYNC BUSY (unicast, seq s)
        Note over C: Continua esperando outro servidor
    end
```

O cliente tenta até três vezes e abre o terminal após `ACCEPTED`. Se vários servidores aceitarem, os não escolhidos podem permanecer reservados; a liberação ainda não está definida.

## Encerramento — implementado na saída normal

```mermaid
sequenceDiagram
    participant C as Cliente
    participant S as Servidor
    C->>S: SYNC CLOSE (seq s)
    S-->>C: SYNC CLOSED (seq s)
    Note over S: Libera a sessão
    Note over C: Limpa a sessão após confirmação válida
    opt Confirmação perdida
        C->>S: Repete CLOSE (seq s)
        S-->>C: Repete CLOSED (seq s)
    end
```

O servidor repete `CLOSED` para o último fechamento enquanto não houver nova sessão. Uma queda abrupta ainda pode deixá-lo ocupado: não existe timeout de inatividade da sessão.

## LCD e LLS — implementados

```mermaid
flowchart LR
    U[Terminal do cliente] --> C{Comando local}
    C -->|lcd caminho| D[Altera diretório local]
    C -->|lls| L[Lista diretório local]
    D --> P[Atualiza L no prompt]
```

Cliente e servidor usam `FileManagerService`, cada um com seu próprio estado e sua própria raiz `~/kcftp`. Esses comandos não usam a rede. O confinamento resolve links simbólicos, mas não impede troca concorrente de links entre validação e uso.

## CD remoto — implementado

```mermaid
sequenceDiagram
    participant C as Cliente
    participant S as Servidor
    C->>S: CD (seq s, Data = caminho)
    alt Diretório válido dentro da raiz
        S-->>C: OK (seq s)
    else Caminho inválido ou fora da raiz
        S-->>C: ERROR (seq s, Data = mensagem)
    end
```

O caminho usa 1 a 117 bytes, sem `cd ` nem terminador nulo. Não há ACK separado do comando. O cliente exibe a mensagem do `ERROR`; `R:` representa o caminho navegado e pode divergir do caminho real se houver links simbólicos.

## LS remoto — implementado; adequação à regra base pendente

```mermaid
sequenceDiagram
    participant C as Cliente
    participant S as Servidor
    C->>S: LS (seq s)
    alt Erro ao montar listagem
        S-->>C: ERROR (seq s)
    else Listagem disponível
        loop Para cada pedaço, começando na seq s
            S-->>C: DATA (seq atual)
            C->>S: ACK (mesma seq do DATA)
        end
        S-->>C: END_TRANSMISSION (próxima seq, sem ACK)
    end
```

- A listagem é ordenada, com um nome por linha. Diretório vazio envia um `DATA` com tamanho 0.
- O cliente em desenvolvimento junta os bytes válidos de `DATA`, com teto de 1 MiB. Um pacote válido repetido recebe novo ACK sem duplicar conteúdo.
- O sender retransmite o pedido `LS` e aceita `DATA` como primeira resposta. Pacotes inválidos são descartados; o cliente aguarda retransmissão quando não há origem confiável.
- Se `END` se perder, o cliente encerra por timeout; o servidor não retransmite nem aguarda ACK do `END`.
- **TODO:** adequar o `LS` à regra base: incluir `START`/`OK` e confirmar o `END` com `ACK`; o comportamento implementado acima permanece em vigor até a alteração.

## GET remoto — fluxo implementado; tratamento de falhas em andamento

```mermaid
sequenceDiagram
    participant C as Cliente
    participant S as Servidor
    C->>S: GET (nome do arquivo)
    S-->>C: START_TRANSMISSION (tamanho em bytes, texto decimal)
    C->>S: OK
    loop Para cada pacote de dados
        S-->>C: DATA
        C->>S: ACK
    end
    S-->>C: END_TRANSMISSION
    C->>S: ACK obrigatório
```

- O servidor aguarda `OK` após `START` e `ACK` após cada `DATA` e após `END`. Durante a recepção, o cliente confirma novamente `START` repetido com `OK` e `DATA` repetido com `ACK`, inclusive entre lotes, sem duplicar os dados.
- Se o `END` não for confirmado, o servidor informa no terminal que não recebeu o ACK.
- O servidor lê blocos de até 5 MiB e os divide em pacotes `DATA` de até 117 bytes, sem enviar `END` entre blocos. Arquivo vazio envia `START` e `END` sem `DATA`.
- O `START` contém o tamanho do arquivo em bytes como texto decimal; arquivo vazio envia `0`. A sequência começa no pedido, avança após `START` e cada `DATA` e é usada no `END`.
- No GET e no PUT, cliente e servidor mostram progresso a cada 1.000 pacotes DATA e ao completar os dados. No GET do cliente, a atualização ocorre após gravar o lote; pacotes repetidos não entram na contagem. O `END` ainda precisa ser confirmado.
- Cliente e servidor usam timeout de 8 segundos. Em teste com interfaces virtuais, um GET retomou após a interface ficar desativada por 5 segundos; o arquivo recebido teve SHA-256 igual. Falhas temporárias de envio `ENETDOWN` e `ENOBUFS` são tentadas novamente dentro do prazo.
- No teste físico, uma primeira tentativa terminou em timeout. Após ampliar a espera do cliente para cobrir as tentativas progressivas do servidor, o GET de 64 MiB concluiu após desativar a interface por 5 segundos, com SHA-256 igual.
- Em outro teste físico, o cabo foi retirado durante o GET de 128 MiB e recolocado após aproximadamente 5 segundos; a transferência concluiu com SHA-256 igual.
- Esses dois testes físicos usaram uma espera de 56 segundos no cliente; após removê-la, a espera voltou a 24 segundos e a retomada nessa configuração ainda precisa ser testada.
- Após o retorno ao terminal, a retransmissão de `END` por perda do ACK final ainda não é tratada.
- A confirmação obrigatória do `END` faz parte da regra base; a adequação do `LS` ainda está pendente.

## PUT remoto — não concluído

```mermaid
flowchart LR
    C[Cliente lê arquivo] -->|dados| S[Servidor recebe e grava]
```

Pendente: implementar `PUT` conforme a regra base, com cliente enviando os dados ao servidor. A direção e os detalhes do pedido, `START` e `OK` ainda precisam ser alinhados. Pacotes repetidos não devem ser gravados duas vezes.

## Pendências gerais

- Adequar `LS` à regra base e definir como ela se aplica a `CD`, sincronização e encerramento; `GET` e `PUT` ainda precisam ser implementados conforme a regra.
- Confirmar quais campos são cobertos pela paridade vertical.
- Definir duplicatas entre comandos e o tratamento de respostas antigas após a volta da sequência de 4 bits.
- Definir liberação de servidores não escolhidos e timeout de inatividade da sessão.
- Concluir `GET` e `PUT` e validar cliente e servidor conectados diretamente por cabo, como exige o enunciado. Wi-Fi e interfaces virtuais são verificações adicionais.
