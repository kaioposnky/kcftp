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
- O enunciado exige paridade vertical de 32 bits. **Pendente:** corrigir a implementação para incluir todos os bytes de dados e comparar os 32 bits; confirmar quais campos são protegidos no protocolo de sala.
- O enunciado exige mensagens de 64 a 128 bytes; a relação dos limites com o quadro serializado ainda precisa ser conferida.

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

## LS remoto — servidor implementado; cliente em andamento

```mermaid
sequenceDiagram
    participant C as Cliente
    participant S as Servidor
    C->>S: LS (seq s)
    alt Erro ao montar listagem
        S-->>C: ERROR (seq s)
    else Listagem disponível
        S-->>C: START_TRANSMISSION (seq s)
        C->>S: ACK (seq s)
        loop Para cada pedaço
            S-->>C: DATA (próxima seq)
            C->>S: ACK (mesma seq do DATA)
        end
        S-->>C: END_TRANSMISSION (próxima seq)
        C->>S: ACK (mesma seq do END)
    end
```

- A listagem é ordenada, com um nome por linha. Diretório vazio envia um `DATA` com tamanho 0.
- O cliente em desenvolvimento junta os bytes válidos de `DATA`, com teto de 1 MiB. Um pacote válido repetido recebe novo ACK sem duplicar conteúdo.
- O sender retransmite o pedido `LS` e aceita `START` como primeira resposta. Pacotes inválidos são descartados; o cliente aguarda retransmissão quando não há origem confiável.
- **Pendente:** recuperar perda do ACK do `END` e definir recuperação de interrupção e repetição do pedido durante a transmissão.

## GET remoto — não concluído

```mermaid
flowchart LR
    C[Cliente solicita arquivo] --> S[Servidor lê arquivo]
    S -->|dados| C2[Cliente recebe e grava]
```

Direção prevista. Mensagens, erros e confirmações ainda precisam ser definidos conforme o protocolo de sala; não presumir que o envio em memória do `LS` serve para arquivos grandes.

## PUT remoto — não concluído

```mermaid
flowchart LR
    C[Cliente lê arquivo] -->|dados| S[Servidor recebe e grava]
```

Direção prevista. A sequência de mensagens e o resultado final ainda precisam de definição. Pacotes repetidos não devem ser gravados duas vezes.

## Pendências gerais

- Corrigir a paridade vertical e concluir o `LS`, inclusive ACK perdido do `END`.
- Definir duplicatas entre comandos e o tratamento de respostas antigas após a volta da sequência de 4 bits.
- Definir liberação de servidores não escolhidos e timeout de inatividade da sessão.
- Concluir `GET` e `PUT` e validar cliente e servidor conectados diretamente por cabo, como exige o enunciado. Wi-Fi e interfaces virtuais são verificações adicionais.
