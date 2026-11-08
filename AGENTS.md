# Regras de colaboração — kcftp

## Trabalhar junto

- Discuta mudanças maiores de fluxo, arquitetura ou protocolo antes de implementar. O objetivo é que o usuário compreenda o código e consiga explicá-lo ao parceiro.
- Quando o usuário estiver implementando, leia o código atual antes de responder ou alterar. Ajude com o próximo passo; não substitua a implementação inteira sem necessidade.
- Antes de afirmar que um serviço ou função não existe, procure no projeto. Reaproveite o que já existe quando o contrato realmente corresponder.
- Não invente requisitos. Diferencie decisões confirmadas, propostas, comportamento implementado e comportamento testado.

## Código simples e responsabilidades

- Prefira código linear, explícito e fácil de acompanhar. Evite ternários longos, expressões compactas, callbacks e máquinas de estados espalhadas.
- Use `CommandDispatcher::receiveData2()` como referência de fluxo linear aprovado: seguir a ordem do protocolo em etapas visíveis, com condições e comentários simples. Ao revisar código do usuário, preserve a estrutura compreensível e faça correções pontuais em vez de substituí-la por uma solução mais abstrata.
- Não crie tipos, enums, conversões, classes ou interfaces que apenas dupliquem responsabilidades. Extraia funções quando elas tornarem o fluxo mais fácil de entender, não apenas para esconder complexidade.
- A `main` monta componentes e coordena a inicialização; não deve conter loops detalhados de protocolo.
- O `CommandDispatcher` coordena comandos remotos, podendo usar `PacketFactory` e serviços de rede. `lcd` e `lls` são locais e não passam pelo dispatcher de rede.
- Compartilhe em `common/` o que realmente serve aos dois lados; `common/` não deve depender de `client/` ou `server/`. Não antecipe interfaces ou abstrações sem uso concreto.
- Use identificadores em inglês. Preserve o estilo existente e prefira chaves e condições claras.

## Comentários

- Escreva comentários em português, naturais e próximos ao estilo do usuário, como em `CommandService::sendData()`.
- Explique etapas importantes e motivos: espera, timeout, sequência, retransmissão, validação e tratamento de erro. Não comente cada linha óbvia.
- Preserve comentários existentes, salvo se o usuário pedir mudança ou se ficarem incorretos com a alteração.

## Protocolo e desenvolvimento

- `project_description.md` e o protocolo definido em sala são as referências. O projeto exige **paridade vertical de 32 bits**; não confunda falhas de implementação com erro na escolha do algoritmo. A correção pendente está registrada no README.
- `Size` conta bytes, não caracteres; texto UTF-8 pode usar mais de um byte por caractere.
- No para-e-espera, correlacione respostas por sequência e endereços. Pacote válido repetido após perda de ACK deve receber outro ACK sem reaplicar dados. Não envie NACK para origem que não seja confiável.
- Deixe claro quem lê o socket em cada operação; não crie leitores concorrentes que disputem respostas.
- Desenvolva um fluxo cliente ↔ servidor por vez. Não antecipe GET/PUT enquanto o trabalho for LS, salvo pedido explícito.
- Quando o usuário decidir deixar uma correção para depois, registre a pendência e não amplie o escopo por conta própria.

## Testes e Git

- Testes com interfaces virtuais são verificações antecipadas. O enunciado exige cliente e servidor em computadores diferentes conectados diretamente por cabo; Wi-Fi ou rede virtual não substituem essa validação.
- Relate apenas cenários efetivamente exercitados e limitações. Não trate caminho feliz como cobertura completa.
- Preserve alterações locais do usuário. Não faça commit ou push sem autorização explícita; inclua somente o escopo combinado. CMake e testes foram deixados fora de commits anteriores por pedido do usuário e não devem ser incluídos automaticamente.
- Ao preparar testes no PC e notebook, informe caminhos dos executáveis, interfaces, cópia e permissões necessárias.

## Comunicação

- Responda em português, diretamente. Explique desacordos com evidência concreta do código e exemplos simples.
- Se o usuário apontar complexidade, simplifique de verdade; não apenas mova o mesmo bloco para outro lugar.
- Para pedidos pequenos, faça somente o pedido. Não adicione infraestrutura ou comportamento não solicitado.
