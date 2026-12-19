# Manutenção do fork

- `lsfg-arisa`: integração e builds de teste do fork. Cada push/PR executa os testes
  de botões e diagnóstico antes de compilar Switch 1 com LSFG.
- `upstream-sync`: espelho limpo do master de chiaki-ng/akira. A atualização usa
  fast-forward e falha se houver reescrita; nunca força a branch do fork.
- `stable`: criada/avançada somente pela promoção de um build testado no Switch.
  Não existe ainda uma versão do fork confirmada fisicamente como estável.

## Baixar e promover

Em Actions → Fork Switch build, abra uma execução verde e baixe o artefato
`akira-testing-<SHA>`. O ZIP contém `akira.nro` e SHA256SUMS. A DLL não é incluída.
Para disparo manual, selecione a branch lsfg-arisa no botão Run workflow.
A versão dentro do aplicativo identifica o commit. Builds de PR são experimentais.

Após testar HOME→PS, Captura abrindo/fechando menu, funções normais ao sair,
reconexão, persistência e LSFG ligado/desligado, execute Promote tested build.
Informe o ID da execução original e confirme o teste físico. A promoção verifica
origem/sucesso e checksum, publica exatamente o NRO testado e guarda uma release
`fork-stable-<SHA>` para retorno. Não recompila o binário na promoção.

## Atualizar upstream

Track clean upstream roda semanalmente na branch padrão ou manualmente.
Para integrar, crie uma branch a partir de lsfg-arisa, faça merge da tag estável desejada (ou upstream-sync quando explicitamente solicitado)
sem squash e abra PR para lsfg-arisa. Resolva conflitos por recurso, rode os testes (incluindo test-lsfg-pacing.sh)
+ build e faça o teste físico antes de promover. Não faça merge direto em stable.
Os workflows de gestão devem existir também na branch padrão para schedule e
workflow_dispatch aparecerem no GitHub.

## Mudanças por recurso

Use branches `feature/lsfg-*`, `feature/input-*`, `feature/dualsense-*` ou
`fix/<recurso>-<problema>` a partir de lsfg-arisa. Um PR por recurso e commits
pequenos; não reescrever o histórico publicado. Use git revert para rollback de
código e a release anterior para rollback no SD. Não guardar NRO/DLL no Git.

## Diagnóstico

Settings → Controls → Diagnostics → Export diagnostic salva
`/switch/akira/diagnostics/diagnostic-latest.txt`. Inclui versão, até 120 amostras
recentes desta execução (~60 segundos), FPS, bitrate, perda, RTT e tempos do
pipeline, além de eventos HOME/PS disponíveis nos logs. Não mede input-to-photon.
Não inclui configuração bruta, PSN, tokens, endereços ou DLL. Sem sessão medida,
o relatório informa que não há amostras. Envie o TXT junto da descrição do bug.
