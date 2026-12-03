# Akira com LSFG e DualSenseFX

Base upstream 1.0.6, commit 00687fb12c39857446b849bf897e24523f72b04d.

## Estado do desenvolvimento

Integração em validação. A compilação completa e o teste físico no Switch ainda estão pendentes.
Esta branch preserva o trabalho recuperado da build anterior e a adaptação para a interface Arisa.

## Recursos do fork

- LSFG nas configurações de imagem, com modo Performance e fluxo 1/2 ou 1/4.
- Atalho do menu e duração de pressão nas configurações de controle.
- Ponte opcional DualSenseFX para o MissionControl modificado.
- Correções de limites de relatórios, sincronização e seleção de controles.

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
