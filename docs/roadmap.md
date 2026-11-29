# Roadmap NexusOS v0.5

A v0.5 prepara a HAL e a separacao entre kernel, arquitetura e plataforma.
A versao publicada continua sendo a v0.4.5; este roteiro nao publica uma nova versao.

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
| 12 | Preservação dos subsistemas genéricos | Planejada |
| 13 | Sistema de compilação e futuros portes | Planejada |
| 14 | Segurança, desempenho e regressão | Planejada |
| 15 | Documentação e publicação | Planejada |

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

## Continuidade

A etapa 12 preservara os subsistemas e os 57 comandos documentados, incluindo
`devices`. A etapa 13 trata a compilacao e futuros portes; a etapa 14 concentra
a regressao completa, seguranca e desempenho. Documentacao e publicacao ficam
na etapa 15. Cada proxima etapa depende de autorizacao antes de ser iniciada.

A lista de comandos vem de `locales/commands.tsv`. Resultados de testes realmente
executados ficam no [CHANGELOG](../CHANGELOG.md#em-desenvolvimento); ter uma suite
configurada na release nao significa que sua execucao completa ja foi concluida.

Validacao desta entrega: cinco alvos unitarios e checker de fronteiras; consulta de
dispositivos em quatro cenarios BIOS/UEFI com e sem disco; terminal-modern rapido
no BIOS, com ajuda dos 57 comandos nos dois idiomas. A regressao completa das
27 suites configuradas para release continua pendente.
