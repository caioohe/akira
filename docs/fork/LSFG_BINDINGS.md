# Preparação antecipada dos bindings LSFG

O runtime resolve `backend::bind` para cada passagem e fase durante a inicialização
GPU, após validar o plano e os descritores. O quadro passa a consultar essa tabela
imutável. O ciclo é o mesmo do scheduler; `reset()` continua alterando apenas o
warmup, sem reiniciar a fase. Uma nova instância reconstrói toda a tabela.

A tabela contém somente metadados CPU, limitada a 4 MiB. Falhas de preparação
impedem ativar o engine, usando o tratamento de erro de inicialização já existente.
Nenhum shader, precisão, flow, sampler, uniform, dimensão, imagem, ordem de dispatch,
barreira ou mecanismo de apresentação foi alterado. A montagem dos handles GPU e
a análise de hazards continuam no caminho original.

## Verificação

`bash scripts/test-lsfg-bindings.sh` usa o código backend da mesma revisão fixa do
LSFG e o grafo real para os quatro modos Performance/Quality e flow 1/2 e 1/4.
Com interfaces sintéticas compatíveis com o grafo (sem DLL), compara todos os campos
com `backend::bind` direto por três ciclos. Cada configuração prepara 600 registros
(100 dispatches × seis fases). Também verifica reconstrução e limpeza após erro
em uma passagem tardia, ciclo zero e ciclo acima do limite. Roda com ASan/UBSan.
O workflow do fork executa o teste antes de compilar o NRO.

O teste não executa shaders nem substitui uma comparação de imagens no Switch.
Ganho de CPU/FPS/latência e equivalência de pixels na GPU permanecem sem medição.
A alteração não tenta corrigir ghosting. Para reverter, reverta somente o commit
que adiciona a tabela preparada.


## Refinamento 1.0.9 — dependências e cadência

Os metadados de barreiras de primitivas, invalidação de imagem e contagem de slots
são simulados uma vez por fase, após a validação dos bindings. O recorder executa
a mesma ordem de operações, sem reanalisar hazards em cada frame. A barreira completa
antes/depois do grafo e o sincronismo display→compute→display permanecem intactos.
O teste compara cada registro com o algoritmo anterior em 3 ciclos, nos 4 presets:
600 registros por preset (100 dispatches × 6 fases).

A cadência descarta o followup obsoleto em transições de pausa e quando um frame
mais novo substitui o anterior, inclusive se o slot estiver ocupado. O teste host
cobre a pausa/retomada rápida e o novo decode ocupado. O renderer limpa o ponteiro
de histórico e os flags ao liberar o engine.

Testes com ASan/UBSan passaram; ausência de execução da DLL/GPU neste ambiente.
Não confundir redução de análise CPU com ganho medido no Switch nem afirmar correção
de ghosting. Continuam necessários testes físicos de reconexão, menu e 720p30.
