# HAL de contexto, processos e escalonador

## Politica e mecanismo

`kernel/process_core.c` mantem PCB/TCB, IDs, estados, fila FIFO, quantum Round
Robin, bloqueio, despertar, espera, join, suspensao e encerramento. Nao conhece
registradores nem chama a troca fisica. `kernel/process.c` coordena essa politica,
pilhas, espacos de memoria, recursos e descritores. Somente o backend implementa
o mecanismo de CPU em `arch/x86_64/context*.c` e `arch/x86_64/asm`.

O TCB contem `hal_execution_context`, armazenamento opaco alinhado de 16 bytes.
Inicialize com zero; nao copie um contexto em uso. O backend verifica tamanho e
alinhamento em compilacao e usa aliasing explicito ao interpretar o armazenamento.
No x86-64, o estado suspenso aponta para a pilha da tarefa; o estado completo
interrompido permanece nessa mesma pilha, sem frame de registradores no PCB/TCB.

`hal_context_initialize` prepara a entrada de uma thread em uma pilha ja mapeada.
No backend atual, seis registros callee-saved, o endereco de retorno e padding
preservam `RSP % 16 = 8` ao entrar no trampoline SysV. A rotina valida tamanho,
alinhamento e overflow antes de escrever. O trampoline generico executa a funcao
da thread e chama `thread_exit` se ela retornar.

## Pilhas e troca

As pilhas de kernel continuam com quatro paginas RW/NX entre duas guardas,
uma de cada lado. Sua alocacao e rollback usam a HAL de memoria; tamanho e
alinhamento de paginas vem da arquitetura. O estado de interrupcoes e tratado
como token opaco pelo runtime.

`hal_context_switch` exige IRQs desabilitadas, contextos distintos e um destino
preparado ou suspenso. O contexto de bootstrap pode estar zerado na primeira
troca. Espaco de memoria e pilha de entrada do kernel sao selecionados antes da
troca. `hal_context_set_kernel_stack` encapsula RSP0/TSS; zero restaura a pilha
de bootstrap existente. Contextos e pilhas devem permanecer vivos ate a CPU
deixar de executa-los.

No caminho cooperativo, o backend salva/restaura os registros exigidos pelo ABI
da chamada. Na preempcao, os stubs salvam todos os GPRs, e o retorno de interrupcao
restaura tambem ponteiros e flags. O EOI acontece antes da troca. A IRQ de
preempcao nao libera pilhas, memoria de usuario nem descritores; a coleta usa
os caminhos de agendamento na pilha de uma tarefa e ignora a tarefa ativa.
A primeira entrada e a retomada continuam com
os mesmos contratos de IRQ e preempcao adiavel.

## Modo usuario

`hal_user_context` descreve entrada, pilha e argumento sem seletores de segmento.
`hal_context_user_initialize` valida o intervalo de usuario, e
`hal_context_user_enter` executa a transicao nativa sem retornar. A representacao
nao garante que os enderecos estejam mapeados: o loader confiavel prepara o espaco
antes de publicar o processo.

`hal_context_user_stack_map` prepara paginas zeradas RW/USER/NX em um espaco
inativo, com acesso exclusivo do chamador. Em falha, desfaz somente os mapas que
criou e devolve seus frames ao PMM do kernel; mapas preexistentes permanecem.
O ponteiro de saida so muda no sucesso. `hal_context_user_stack_pointer` escolhe
o SP inicial da imagem plana segundo o ABI da arquitetura (topo menos oito no
x86-64). Na etapa 8, o layout argc/argv/auxv dos ELF foi separado no backend de
executaveis, conforme [API, ABI e executaveis](syscall-elf-boundary.md).

Seletores Ring 0/Ring 3, INT80, frame nativo, validacao de retorno, TSS e IRETQ
ficam privados. Antes de atender uma syscall, o backend confirma origem de
usuario, limites do frame na pilha da thread e RSP0. So entao habilita IRQs para
permitir bloqueio; desabilita novamente antes do retorno. Retornos com seletores,
enderecos ou flags proibidos encerram o processo, mantendo a politica existente.
A conversao de argumentos de syscall ainda pertence ao dispatcher x86-64.

Falhas de usuario sao convertidas em `hal_fault_info` antes de chegar ao runtime
generico. Ele registra diagnosticos e encerra o processo, preservando status e
limpeza. O codigo nativo da falha permanece um dado de diagnostico; o runtime nao
interpreta os registradores. Falhas de kernel e excecoes criticas seguem fatais.

## Requisitos futuros: FPU/SIMD e SMP

O kernel continua compilado com `-mgeneral-regs-only`, e tarefas de usuario nao
podem usar FPU/SIMD. Os probes de #NM continuam ativos. O contexto atual nao salva
x87, MMX, SSE, AVX, estado XSAVE, FS/GS de TLS nem registradores de depuracao.
Habilita-los exigira selecao por CPUID/XCR0, area alinhada e dimensionada para
FXSAVE/XSAVE, inicializacao sem dados de outro processo, salvamento/restauracao
em cada troca e testes de isolamento e preempcao. Apenas ampliar o handle nao
seria suficiente.

Uma CPU permanece online. IRQs locais protegem o manager atual; isso nao e um
lock SMP. SMP exigira estado corrente e TSS/pilhas por CPU, sincronizacao das
filas e do ciclo de vida, propriedade/migracao de contextos, reschedule remoto,
TLB shootdown e garantia de que nenhuma CPU usa recursos antes de libera-los.
NMI nao participa da troca nem pode acessar os hooks de inspecao dos autotestes.

## Verificacao

`make check-hal-context-unit` usa ASan/UBSan com otimizacao para validar o frame
inicial, canarios externos, limites, retorno de usuario e rollback de pilha.
`check-processes-unit` e `check-scheduler-unit` preservam a cobertura de IDs,
estados, join, orfaos, FIFO, quantum e 5.000 ciclos da fila.

Os autotestes nativos ficam em `arch/x86_64/process_selftest.c`, separados do
runtime. `make check-processes` exige o marcador da HAL de contexto e testa
guardas, grupos, wait/kill e recursos. `make check-scheduler` valida preempcao
sem yield, os 15 GPRs, RFLAGS/DF, suspensao e concorrencia com alocadores.
As suites de usuario, syscalls, ELF, diagnosticos e arquivos verificam as
transicoes e a limpeza na CPU. A configuracao de release conserva 27 suites e os testes unitarios.
Os resultados da ISO publicada ficam nas [notas da v0.5](releases/v0.5.md).
