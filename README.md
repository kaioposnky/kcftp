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
  protocol/   # formato da mensagem trocada na rede (enquadramento, OK/ERR)
  infra/      # sockets TCP e utilitários de I/O usados pelos dois apps
server/       # código do servidor
  main.cpp    # fino: lê argv, monta infra + services, roda o loop de accept
  models/     # structs do domínio do servidor, sem I/O
  infra/      # persistência de credenciais, logger, relógio
  services/   # regras: autenticação, roteamento de comandos
client/       # código do cliente
  main.cpp    # fino: lê argv, monta infra + services, roda o loop de interação
  models/     # structs do estado do cliente, sem I/O
  infra/      # wrapper de socket, I/O de terminal
  services/   # fluxo de autenticação, envio de comando → espera resposta
```

## Contrato de cada pasta

1. `models/` — apenas dados. Structs + (de)serialização para o formato da
   rede. Sem socket, sem arquivo, sem `cout`.
2. `infra/` — tudo que toca o mundo externo: sockets, arquivos, relógio,
   terminal. Conhece `models`.
3. `services/` — a lógica de verdade: validação, regras, orquestração.
   Recebe models + infra e devolve respostas. Sem loops crus de
   `recv`/`send` (isso é papel da infra).
4. `main.cpp` — só composição. Se passar de ~50 linhas, algo vazou para ele.
