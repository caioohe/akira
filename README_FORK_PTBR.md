# Akira com LSFG e DualSenseFX

Base da integração: upstream estável **1.0.9**, commit `cabe426b13aece1064636fc071a1f067df94d5c3`.
A branch `upstream-sync` continua sendo o espelho limpo do upstream, inclusive versões RC.

## Estado do desenvolvimento

A compilação ARM64 da integração 1.0.9 deve ser validada pelo workflow Fork Switch build.
Os resultados da build 1.0.6 mencionados abaixo são históricos. O teste físico no Switch continua pendente.
Esta branch preserva o trabalho recuperado da build anterior e a adaptação para a interface Arisa.

## Recursos do fork

- LSFG nas configurações de imagem, com modo Performance e fluxo 1/2 ou 1/4.
- Atalho do menu e duração de pressão nas configurações de controle.
- Ponte opcional DualSenseFX para o MissionControl modificado.
- Correções de limites de relatórios, sincronização e seleção de controles.
- O upstream 1.0.7 removeu o backend akira-input. A build customizada mantém o backend estendido opcional do fork (incluindo DualSenseFX) e usa a leitura HID do Npad selecionado para a escolha L+R; o backend HID simplificado permanece no código do upstream, mas não é o backend ativo desta build.
- LSFG: preparação antecipada das barreiras de dependência e dos limites de slots; a ordem, os shaders, o cache de imagens e a precisão não foram alterados. Cancelamento de apresentações pendentes ao pausar/retomar ou receber um novo quadro.
- Interface do LSFG traduzida para português brasileiro.
- Testes host: HOME/Captura, diagnóstico, equivalência de bindings/barreiras nos quatro modos e 18 testes de apresentação, temporização e áudio passaram. Isso não mede FPS, ghosting ou latência real.

LSFG exige stream 720p30 e uma cópia licenciada de Lossless.dll em /switch/akira/lsfg/Lossless.dll.
As configurações de geração de quadros valem na próxima conexão.

## Atualizações futuras

A branch master acompanha a base upstream. A branch lsfg-arisa contém as alterações do fork.
Para atualizar, busque chiaki-ng/akira e integre master na branch do fork, revise conflitos e execute os testes e a compilação.
O executável distribuído deve manter o nome akira.nro.

## Compilação

Use as dependências e o procedimento de compilação do upstream.
Prepare a biblioteca LSFG com scripts/build_lsfg_switch.sh e configure o aplicativo com -DAKIRA_LSFG=ON.
A biblioteca Arisa deve corresponder ao submódulo fixado pelo upstream.

## Licenças

Preserve LICENSE.md e os avisos dos arquivos. O runtime LSFG inclui código e atribuições dos projetos DraSticDS_nx e LSFG Deko3D.
A DLL proprietária é fornecida pelo usuário e fica fora do repositório.


## Validação da build de teste

Build 1.0.6-lsfg-ds+c3b6dd9, arquivo akira.nro.
- 16 testes de apresentação, temporização, áudio e ajustes passaram com ASan/UBSan.
- A DLL licenciada passou pela validação nativa em 100 módulos e 4800 combinações de fases/dimensões.
- Versão NACP, identificação do executável, opções do fork e recursos RomFS conferidos.
- Delay, qualidade visual, reconexão e estabilidade em sessão precisam de teste no console.

SHA-256 do NRO de teste
15e66a82f4ab608f0b7a707f4e2d14f1de2fe816544ca535d2cee20a219df6ca


## Botões do Switch durante a transmissão

Ative Settings > Controls > Switch HOME / Capture / Share e reconecte a transmissão.
O modo inicia desligado para preservar configurações existentes.

- HOME pressiona o botão PS, incluindo a duração da pressão.
- Uma pressão curta em Captura abre o menu do Akira ao soltar.
- Minus envia Share e substitui sua atribuição comum durante a transmissão.

Ao abrir o menu, exibir um diálogo ou encerrar a transmissão, o bloqueio do HOME é liberado.
Ao retomar, um HOME que já esteja pressionado precisa ser solto antes de enviar PS.
O recurso exige modo de aplicativo completo. Se o acesso aos botões do sistema falhar, os atalhos anteriores continuam disponíveis.
Testes do ciclo de ativação e restauração podem ser executados com scripts/test-system-buttons.sh.
O comportamento físico exige validação no Switch.


## Botões de sistema no editor original

Na transmissão, abra Button Mapping e configure os alvos PS, Share e Akira menu.
No Switch 1, os padrões são HOME → PS, Minus → Share e Capture → menu.
A Captura abre e fecha o menu sem screenshot. No menu, HOME volta ao sistema.
Ao encerrar a sessão, todos os botões de sistema são liberados.
HOME requer execução em modo completo (Application); modo applet não é suficiente.
O editor também permite gravar HOME/Capture. A antiga opção separada migra para
o mapa de botões e não sobrescreve novas edições. Configurações personalizadas
anteriores são preservadas; confira o alvo PS ou restaure os padrões se necessário.
A leitura e o envio físicos ainda precisam ser validados no Switch.


### HOME: investigação e correção da leitura

O bloqueio do HOME não é uma confirmação de entrada. A implementação anterior
ativava a memória compartilhada e lia somente seu estado mais recente. A nova
leitura usa hidsysAcquireHomeButtonEventHandle numa thread de prioridade 0x20,
seguindo o mecanismo usado pelo Moonlight-Switch/Borealis (referência analisada:
XITRIX/borealis ecd896f068efe1899c09cf7b14ba548507fe7cec,
library/lib/platforms/switch/switch_input.cpp). O evento é compartilhado com AM;
o leitor precisa observar e limpar as transições antes dele.
A captura reserva um pulso para toques curtos entre atualizações da transmissão.
A thread e o handle são encerrados ao liberar o HOME; falhas de aquisição ou
prioridade não deixam o botão bloqueado pela nova rotina.
Logs HOME: physical edge e HOME: mapped distinguem leitura física e saída PS.
Testes simulados cobrem pressionar/soltar, toque rápido, retomada, falhas e liberação.
Isso não substitui o teste físico: o evento compartilhado ainda pode sofrer
interferência de AM ou de outros sysmodules. Não foi validado no console.


## Desenvolvimento e downloads

Consulte [manutenção do fork](docs/fork/MAINTENANCE.md) para builds automáticos,
promoção de versões testadas, atualização upstream e exportação de diagnóstico.
