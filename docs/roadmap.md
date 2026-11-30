# Roadmap NexusOS v0.5

O planejamento da interface grafica esta no [roadmap v0.6](roadmap-v0.6.md).
Este documento conserva as entregas da v0.5.

A v0.5 prepara a HAL e a separacao entre kernel, arquitetura e plataforma.
A versao publicada e v0.5; os contratos, limites e resultados estao nas notas da versao.

| Etapa | Assunto | Situacao |
| --- | --- | --- |
| 1 | Auditoria da arquitetura atual | Concluida |
| 2 | Organização do código-fonte | Concluida |
| 3 | HAL — CPU e operações fundamentais | Concluida |
| 4 | HAL — Interrupções e exceções | Concluida |
| 5 | HAL — Temporizador e relógio | Concluida |
| 6 | HAL — Memória física e virtual | Concluida |
| 7 | Processos, threads e escalonador | Concluida |
| 8 | Syscalls e executáveis | Concluida |
| 9 | Bootloader e plataformas | Concluida |
| 10 | Drivers e gerenciamento de dispositivos | Concluida |
| 11 | Energia e controle da máquina | Concluida |
| 11.5 | Consulta de dispositivos no terminal | Concluida |
| 12 | Preservação dos subsistemas genéricos | Concluida |
| 13 | Sistema de compilação e futuros portes | Concluida |
| 14 | Segurança, desempenho e regressão | Concluida |
| 15 | Documentação e publicação | Concluida |

## 11.5. Consulta de dispositivos no terminal

Inserida entre energia e preservacao dos subsistemas, esta entrega expoe o
catalogo existente ao terminal. Nao acrescenta drivers nem novos dispositivos.

- [x] Listar ID, nome, classe, barramento e estado com devices
- [x] Exibir detalhes e ultimo erro registrado com devices ID
- [x] Validar IDs e tratar catalogo vazio e dispositivo inexistente
- [x] Traduzir campos, descricoes, estados e erros em pt-BR/en-US
- [x] Integrar ajuda centralizada e autocompletar
- [x] Adicionar testes locais e QEMU em BIOS/UEFI
- [x] Atualizar guias, README, CHANGELOG e roadmap
- [x] Usar somente dispositivos registrados, sem implementar drivers novos

Uso: `devices` lista os registros; `devices ID` mostra detalhes e o ultimo erro,
com descricoes em portugues e ingles. Veja [Dispositivos e drivers](devices.md).

## 12. Preservacao dos subsistemas genericos

Verificar arquivos, executaveis, comandos, texto, entrada e configuracoes apos
a separacao da HAL. A [matriz de preservacao](subsystems.md) associa cada contrato
a testes locais e QEMU. `make check-subsystems` executa o conjunto por assunto,
com no maximo duas VMs e verificacao da identidade dos artefatos e entradas.

A compatibilidade inclui os 57 comandos, inclusive `devices`, suas faixas de
argumentos, grupos, ajuda traduzida e autocompletar. O checker rejeita transportes
de hardware nos subsistemas genericos. Novos portes e selecao de toolchain ficam
na etapa 13; a regressao completa de release fica na etapa 14.

Validacao de preservacao concluida com 47 alvos locais, checker e 11 suites QEMU
em BIOS/UEFI, incluindo ELF rapido. Entradas e artefatos identicos durante os
testes; as 27 suites completas de release continuam pendentes. A etapa 13
aguarda autorizacao.

## 13. Compilacao e futuros portes

A selecao por ARCH separa fontes e flags do backend, toolchain, linker scripts
e artefatos. O [guia de compilacao](build-portability.md) documenta o build x86-64,
as copias de compatibilidade, os testes de isolamento e os requisitos para
implementar ARM64/RISC-V. Nenhum novo porte e anunciado por esta organizacao.

Validacao concluida: 48 alvos locais e nove suites QEMU em BIOS/UEFI, incluindo
ISO, GDB, probes de usuario, ELF e persistencia. Builds isolados verificaram flags,
incremento, exports antigos e rejeicao de objeto i686. Artefatos nativos e copias
publicas permaneceram identicos durante os testes. A etapa 14 aguarda autorizacao.

## 14. Seguranca, desempenho e regressao

A [validacao da candidata](validation.md) combina os testes locais e as 27 suites
existentes, auditoria de opcodes, comparacao com a tag v0.4.5 e estabilidade
continua de 10 a 15 minutos. Os resultados pertencem aos hashes testados; uma recompilacao para
publicacao precisa de resultados correspondentes ao novo artefato.

Validacao de seguranca/desempenho concluida: 49 alvos locais e 27 suites, auditoria
de opcodes e 615.1s de estabilidade BIOS. A comparacao com v0.4.5
e a identidade da candidata estao no guia. A etapa 15 aguarda autorizacao.

## Continuidade

A etapa 12 verifica a preservacao dos subsistemas e dos 57 comandos documentados,
incluindo `devices`. A etapa 13 trata a compilacao e futuros portes; a etapa 14 concentra
a regressao completa, seguranca e desempenho. Documentacao e publicacao ficam
na etapa 15. Cada proxima etapa depende de autorizacao antes de ser iniciada.

A lista de comandos vem de `locales/commands.tsv`. Resultados de testes realmente
executados ficam no [CHANGELOG](../CHANGELOG.md#em-desenvolvimento); ter uma suite
configurada na release nao significa que sua execucao completa ja foi concluida.

Validacao da consulta de dispositivos: cinco alvos unitarios e checker de fronteiras; consulta de
dispositivos em quatro cenarios BIOS/UEFI com e sem disco; terminal-modern rapido
no BIOS, com ajuda dos 57 comandos nos dois idiomas. A regressao completa das
27 suites configuradas para release continua pendente.

## Publicacao v0.5

Guia de arquitetura, contratos HAL, drivers, ABI, limites e futuros portes
consolidados. VERSION=0.5; ISO congelada validada e publicada com SHA256.
Veja as [notas da versao](releases/v0.5.md).
