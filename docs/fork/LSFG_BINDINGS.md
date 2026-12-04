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
