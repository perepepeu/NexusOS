# NexusOS v0.6 — Interface Grafica

A versao publicada permanece [v0.5](releases/v0.5.md). A v0.6 pretende iniciar
no desktop por padrao, permitir terminal exclusivo no boot e transicoes `gui` /
`exitgui` sem reiniciar. Aplicativos graficos deverao ser processos de usuario
independentes. Toda funcionalidade existente desde a v0.0.1 deve ser preservada.

Este roteiro recebe somente as etapas enviadas e autorizadas pelo usuario.
Nao autoriza implementar dependencias antecipadamente ou iniciar outra etapa.
O [roadmap v0.5](roadmap.md) conserva o historico da versao anterior.

## Etapa 1 — Auditoria e planejamento grafico

Situacao: concluida, 12/12 itens; somente planejamento e medicao, sem GUI implementada.

- [x] Auditar o renderizador existente da v0.5
- [x] Auditar a HAL de video e o framebuffer
- [x] Identificar componentes reutilizaveis
- [x] Definir a arquitetura do subsistema grafico
- [x] Definir fronteiras entre kernel, servidor grafico e aplicativos
- [x] Definir propriedade e ciclo de vida das superficies
- [x] Definir limites de resolucao, memoria e quantidade de janelas
- [x] Registrar desempenho e consumo de memoria da v0.5 como referencia
- [x] Definir o protocolo grafico inicial
- [x] Definir requisitos de seguranca e isolamento
- [x] Planejar a inicializacao grafica automatica e o modo terminal alternativo
- [x] Documentar a identidade visual pretendida

Decisoes e evidencias: [planejamento grafico](graphics-plan.md).
Resultados medidos: [referencia v0.5 e validacao](graphics-baseline.md).

Nenhuma etapa seguinte foi recebida ou autorizada. A arquitetura e os limites
acima sao contratos de projeto para implementacoes futuras, nao funcionalidades
disponiveis na ISO v0.5.
