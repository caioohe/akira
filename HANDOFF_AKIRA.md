# Handoff — Akira Switch 1 / LSFG / DualSense
Atualizado em 05/12/2026. Leia este arquivo antes de alterar o fork.

## 1. Repositório e revisão de referência

- Fork público: https://github.com/caioohe/akira
- **Branch de trabalho: lsfg-arisa. Não usar master como base do aplicativo customizado.**
- Upstream: https://github.com/chiaki-ng/akira
- Base upstream integrada: 00687fb12c39857446b849bf897e24523f72b04d (1.0.6).
- HEAD conferido antes deste handoff: **973e337489d9a84adac72c655fd37deb6b565426**.
- A build correspondente terminou com sucesso: https://github.com/caioohe/akira/actions/runs/47252763332
- Versão entregue: **1.0.6-lsfg-ds+973e337**.
- Artefato Actions: `akira-testing-973e337489d9a84adac72c655fd37deb6b565426`, ID 15803564246.
- NRO entregue: 27.342.504 bytes.
- SHA256 do NRO: `b8ec7c3673bccfae3c973c3d66428ccf6f0d771b6cb751ae9af1066fcfed57ce`.
- O commit deste documento será posterior à revisão acima. Uma alteração de documentação pode disparar outra build; não confundir essa build com a já entregue.
- Os artefatos Actions têm expiração. Não guardar binários grandes ou DLL no Git.

`master` contém a base original e os workflows de gestão necessários à branch padrão.
`upstream-sync` é a referência limpa do upstream, não uma atualização automaticamente integrada.
`stable` só deve ser criada/avançada pela promoção de um binário confirmado no Switch.
Não há confirmação física nesta conversa para chamar a build atual de estável.

## 2. Usuário e objetivos

Caio prefere português brasileiro, comunicação direta, investigação e validação antes de promessas.
Hardware: Nintendo Switch 1 OLED com Atmosphère; PS5; DualSense opcional via
MissionControl/DualSenseFX. Foi informado firmware 23.5.0 do Switch.
O app deve manter a UI original do Akira/Arisa e integrar recursos aos controles nativos
da interface, evitando opções paralelas que sobrescrevam o editor upstream.
**Preservar sempre o nome do arquivo: akira.nro.** Identificar builds pela versão interna,
commit e pasta de entrega, não renomeando o NRO.
A rede anteriormente usava PS5 em 2,4 GHz; o usuário depois corrigiu a rede e disse
que parte da impressão de delay não era real. Não atribuir todo problema ao LSFG.

## 3. Linha histórica útil

O projeto começou num fork do LunarNX e migrou para Akira. Recursos antigos pedidos
no LunarNX não devem ser tratados automaticamente como presentes no Akira.
O Akira passou por redesign completo; a base atual é 1.0.6, não 0.6.2/0.7.0.
Houve builds antigas com identificação incorreta e sem opções visíveis; sempre conferir
metadados internos e recursos embarcados do NRO.
Um crash de Atmosphère após forwarder foi associado pelo usuário a sysmodules.
Não usar esse episódio como prova de bug no aplicativo.

Commits relevantes:
- cd7764be8b5e5d953ab5932220850e10f91d10bf: integração dos botões ao mapeador original e Captura no menu.
- 59fb1cfd6f9c5b417201fe38bfd12f5fd7720f0c: leitor HOME baseado em eventos hid:sys.
- e4d278e7517ebae24391f11d99e1871f5b029e26: infraestrutura do fork.
- e0066dccc9b8f1f759fc977c66cc496aef5fc521: exportação de diagnóstico.
- 31bf96da7e8e8e9d015e11eacc565753fa7cd9e9: bindings LSFG preparados por fase.
Os commits posteriores corrigiram dependências/configuração da build automática.
Consulte o histórico para detalhes em vez de reconstruir mudanças a partir deste resumo.

## 4. HOME, Captura e Share

Comportamento solicitado:
- Durante transmissão: HOME físico do Switch envia **PS** ao PS5.
- Captura abre o menu Akira; com ele aberto, Captura fecha o menu/retoma a transmissão,
  sem screenshot.
- Minus envia Share.
- No menu de transmissão, HOME volta à função normal do Switch.
- Ao encerrar sessão, liberar as funções de sistema.
- Tudo configurável pelo **Button Mapping original**, sem checkbox que force bindings.

A leitura anterior bloqueava HOME e consultava hidGetHomeButtonStates; o usuário
testou e relatou apenas o aviso de que HOME não podia ser usado, sem acionar PS.
**Essas builds anteriores falharam no teste físico.**
A revisão posterior usa hidsysAcquireHomeButtonEventHandle numa thread de prioridade
0x20, seguindo o mecanismo observado no Moonlight-Switch/Borealis.
Referência analisada: XITRIX/borealis ecd896f068efe1899c09cf7b14ba548507fe7cec,
library/lib/platforms/switch/switch_input.cpp.

O evento é compartilhado com AM e há uma disputa para observar/limpar as transições.
Não prometer confiabilidade absoluta apenas com base nos testes host.
O leitor mantém estado de pressionamento e preserva pulso de toque rápido.
A rotina libera thread/handle/bloqueio ao sair; falhas de aquisição/prioridade
têm tratamento de rollback. HOME exige modo completo de aplicativo.
A Captura no editor não deve fechar o menu enquanto o usuário grava um binding.
Os leitores do menu/editor compartilham contagem de proprietários para evitar
uma rotina liberar a captura ainda usada pela outra.
Caminhos de controle nativo também recebem os bindings de sistema; revisar regressões
com Sony nativo e controle comum.

Arquivos:
- source/platform/pads/extended/system_buttons.cpp e header correspondente.
- source/play/input_manager.cpp e include/play/input_manager.hpp.
- source/play/controller_settings.cpp, button_board.cpp, combo_capture.cpp.
- source/app/arisa/pad_capture.cpp, stream_driver.cpp.
- source/platform/pads/extended/pad_path_mc.cpp e pad_path_fx.cpp.
- include/play/switch_button.hpp: HOME/Capture sintéticos em bits altos, não bits Npad normais.
- include/play/remap_target.hpp: Menu é alvo virtual, não botão transmitido ao PS5.

Logs: `HOME: physical edge pressed=...` e `HOME: mapped pressed=... PS=...`.
Esses logs distinguem leitura e estado produzido pelo InputManager; não são confirmação
de que o PS5 recebeu/executou o comando.
Configurações antigas são migradas e personalizações preservadas. Se HOME não estiver
no alvo PS, conferir o mapa salvo antes de culpar o leitor.

## 5. LSFG e otimização atual

Runtime nativo Deko3D, shaders preparados a partir da DLL do usuário:
`sdmc:/switch/akira/lsfg/Lossless.dll`.
Não redistribuir a DLL. Não alegar validação com ela se não foi realmente fornecida/executada.
O caminho atual só ativa LSFG para perfil **1280×720 a 30 FPS solicitados**.
Gera um quadro intermediário. Não há detecção confiável de FPS real do jogo;
o usuário pediu remover a detecção antiga de 30 FPS que reconhecia jogos incorretamente.
Um stream solicitado a 30 FPS não prova que o conteúdo do jogo tenha essa cadência.

Padrão: Performance, flow 1/4. Usuário relatou ghosting mesmo em
**Performance + flow 1/2**. Quality + 1/2 foi sugerido para comparação, sem resultado
confirmado. Ghosting, sobretudo HUD/bordas, continua pendente.
A otimização atual **não é correção de ghosting**.

Arquivos:
- source/platform/video/deko3d/lsfg/native_lsfg.cpp
- source/platform/video/deko3d/lsfg/prepared_bindings.hpp
- source/platform/video/deko3d/renderer.cpp
- source/app/arisa/deko3d_presenter.cpp
- cmake/lsfg.cmake; scripts/build_lsfg_switch.sh
- docs/fork/LSFG_BINDINGS.md

A tabela PreparedBindings resolve backend::bind uma vez por passagem/fase,
depois consulta metadados CPU imutáveis. Quatro modos investigados têm 100 dispatches
e seis fases: 600 registros por configuração. Limite de tabela 4 MiB.
Validações foram deslocadas para inicialização, não removidas.
Falhas de preparação impedem ativação do engine; não publicar tabela incompleta.
Warmup/reset/avanço de fase, shaders, flow, precisão, samplers, uniforms, ordem,
barreiras e apresentação permanecem no caminho anterior.
Os handles GPU e a análise de hazards ainda são montados a cada passagem.
**Não há medição de ganho de FPS/CPU/latência no Switch.**
Testes de bindings usam interfaces sintéticas compatíveis com o grafo real,
não a DLL nem execução GPU; não provam equivalência de pixels.

Correção importante da investigação:
A fila LSFG NÃO é ociosa. O renderer expõe computeQueue(), e o presenter usa
submitOnCompute com fences display→compute→display. Ela tem scratch configurado.
Não removê-la como otimização trivial.
Deko3D capture/replay não admite operações de compute; não gravar todo pipeline
por esse mecanismo.
Há possíveis realocações de command memory e barreiras próximas para estudar,
mas nenhuma foi removida e não foi provado desperdício em uso real.

Histórico de bugs que merecem regressão: flickering preto, fechar transmissão
com +/−, pausar/retomar, reconectar, salvar preferências LSFG.
Relatos antigos não confirmam presença desses mesmos bugs na build atual.

## 6. Diagnóstico

UI: Settings → Controls → Diagnostics → Export diagnostic.
Saída: /switch/akira/diagnostics/diagnostic-latest.txt.
Implementação: include/log/diagnostic_export.hpp e SettingsModel::exportDiagnostics.
StreamDriver registra em memória até 120 amostras recentes (~60 s).
Inclui versão, FPS, source FPS, RTT/validade, perda, bitrate, decode/present e drops,
mais eventos HOME permitidos nos logs.
Sem sessão amostrada, informa que não há métricas.
Não inclui configuração bruta, credenciais, PSN, tokens, IPs, nomes de console ou DLL.
A exportação de logs é limitada e filtrada; não substituir por cópia irrestrita.
Os tempos são de software/pipeline, não input-to-photon.
O usuário já tentou filmar a 120 FPS; tela piscando na câmera atrapalha medição.
Não apresentar essas métricas como latência total física medida.

## 7. Build e testes

Leia docs/fork/MAINTENANCE.md e os scripts atuais.
Preferir GitHub Actions → Fork Switch build na branch lsfg-arisa.
Cada push/PR roda testes e, se passarem, compila com LSFG e verifica NRO.
O artefato contém akira.nro e SHA256SUMS. Conferir checksum e revisão interna.
Imagem docker/nx/Dockerfile usa base SDK fixada e native-deps verificados por hash.
UAM requer Bison, Flex, Python3 e Mako. Faltas de Bison/Mako causaram as primeiras
falhas do CI; a imagem agora instala/verifica essas ferramentas.

Checkout:
```bash
git clone --branch lsfg-arisa https://github.com/caioohe/akira.git
cd akira
git config --global url.https://github.com/.insteadOf git@github.com:
git submodule update --init library/arisa library/libchiaki-core library/lwip library/tomlplusplus library/switch-wireguard
```

Evitar update recursivo indiscriminado: submódulos aninhados podem tentar SSH.
SDK local temporário pode ser perdido entre sessões; não presumir cache ou login.
Não usar uma pasta local antiga como fonte de verdade: verificar git status/HEAD
e recuperar o código do GitHub sem apagar alterações do usuário.

Testes host:
```bash
bash scripts/test-system-buttons.sh
bash scripts/test-diagnostic-export.sh
bash scripts/test-lsfg-bindings.sh
```

Build reproduzível:
```bash
docker build -f docker/nx/Dockerfile -t akira-fork-builder .
docker run --rm -v "$PWD:/work" -w /work -e BUILD_JOBS=2 akira-fork-builder bash scripts/build-fork-nx.sh
```

O script prepara LSFG, instala Arisa em build/fork-prefix e gera build/fork-nx/akira.nro.
scripts/verify-fork-nro.py verifica estrutura, revisão e presença dos recursos esperados.
A imagem usa cache no workflow. O script limita jobs para reduzir pressão de memória.
Builds passadas com paralelismo alto causaram lentidão grave; não aumentar sem medir.

Workflows:
- fork-nx.yml: testes, build e artefatos.
- fork-upstream.yml: acompanha upstream limpo; integração no fork é deliberada.
- fork-promote.yml: exige execução bem-sucedida e confirmação de teste físico,
  promove exatamente o artefato testado, sem recompilar.
- ci.yml herdado: jobs redundantes desabilitados neste fork.
Workflows de gestão também estão na branch padrão para schedule/dispatch.

## 8. Próximos passos e critérios de validação

1. Pedir resultado do usuário para a build 973e337: HOME realmente acionou PS?
   Captura abriu E fechou o menu? O editor gravou corretamente? Não há confirmação aqui.
2. Conferir logs exportados e bindings salvos se o problema persistir.
3. Comparar LSFG anterior/atual com mesmo perfil, preset e jogo, medindo estabilidade,
   custo CPU/GPU e artefatos. Não prometer percentual de ganho sem medição.
4. Investigar ghosting separadamente. Não alterar qualidade para declarar otimização
   sem perda; preservar opções existentes e oferecer reversão.
5. Testar encerrar sessão, reconectar, pausas/menu, persistência, applet/full application,
   controles Switch e DualSense quando disponível.
6. Não promover stable sem confirmação física.
7. Atualizar upstream por branch separada/PR e tratar conflitos por recurso.

Não há autorização para enviar mensagens externas em nome do usuário.
A autorização ampla do projeto permite editar/publicar o fork, mas não inventar
resultados de teste nem expor dados pessoais. Manter credenciais/configurações do SD fora do Git.
