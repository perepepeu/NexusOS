# HAL de CPU e sincronização

## Interfaces públicas

- `hal/cpu.h`: identificação da arquitetura e CPU, capacidades, inicialização,
  identidade lógica e operações de espera/parada.
- `hal/types.h`: `hal_phys_addr_t` (64 bits), `hal_virt_addr_t` (largura do
  ponteiro) e `hal_cpu_id_t`. São aliases sem conversão automática ou validação
  de mapas; não tornam endereços físicos diretamente dereferenciáveis.
- `hal/atomic.h`: atomics lock-free de 32/64 bits e barreiras. O compilador
  deve suportar essas larguras sem runtime `libatomic`; o build verifica isso.
- `hal/spinlock.h`: trylock, lock/unlock e variantes que preservam o estado IRQ.

`hal_cpu_query` identifica a CPU sem instruções privilegiadas. A informação
inclui vendor, família/modelo/stepping, largura de palavra, ordem de bytes,
larguras de endereço suportadas e capacidades MSR/APIC/x2APIC/SYSENTER/NX/
long mode/TSC/FPU/SSE2/XSAVE. Capacidade detectada não implica recurso habilitado;
largura virtual suportada não informa se LA57 está ativo. Não se deduz frequência
do TSC nem se usa TSC como relógio nesta etapa.

`hal_cpu_init` é chamado na CPU de boot após GDT/IDT e antes das tarefas.
É idempotente e aplica uma vez a política da v0.4.5: INT80 como única entrada
de syscall, bases FS/GS limpas, SYSENTER desativado quando disponível,
CR0.TS para bloquear FPU/SIMD sem contexto salvo, FSGSBASE e RDPMC de usuário
desativados. `hal_cpu_get_info` retorna NULL antes da inicialização.
As verificações de NX e a ativação de NX/WP continuam na inicialização do VMM,
usando as capacidades consultadas pela HAL.

## Espera e parada

- `hal_cpu_relax`: dica de espera ativa; não dorme nem garante ordenação.
- `hal_wait_interrupt`: HLT, exigindo IRQs já habilitadas.
- `hal_enable_and_wait`: STI/HLT sem janela entre habilitação e espera.
- `hal_idle_wait`: usado pelo idle do escalonador com IRQs mascaradas na entrada;
  habilita, espera e retorna mascarado, preservando a sequência STI/HLT/CLI.
- `hal_cpu_halt`: parada fatal sem retorno, com IRQs mascaradas.

## Atomics, barreiras e locks

Loads são acquire; stores são release; exchange, fetch-add e CAS bem-sucedido
são acquire/release. CAS é forte; na falha faz acquire e atualiza `expected`.
Fetch-add retorna o valor anterior e faz wrap unsigned na largura do tipo.
Use os inicializadores antes de publicar os objetos. Não compacte, copie ou
acesse diretamente o armazenamento de um atomic publicado.

`hal_compiler_barrier` ordena apenas o compilador. As barreiras de leitura,
escrita e memória têm semântica acquire, release e seq_cst. Elas não substituem
acessos atômicos para dados concorrentes e não são contratos de ordenação MMIO
ou DMA de dispositivos.

Spinlocks não são recursivos. Não se pode dormir, fazer yield ou adquiri-los
em NMI. Locks simples exigem preempção desativada ou ausente; locks usados por
tarefa e IRQ devem usar `hal_spin_lock_irqsave`/`hal_spin_unlock_irqrestore`.
As variantes IRQ preservam o estado anterior, inclusive em regiões já mascaradas.
Não foram substituídas as regiões de preempção do armazenamento/VFS por locks
que manteriam IRQs desativadas durante I/O bloqueante.

## Backend e limites

`arch/x86_64/cpu.c` implementa inicialização e espera;
`arch/x86_64/cpu_info.c` decodifica CPUID, inclusive folhas ausentes;
`arch/x86_64/include/arch/cpu.h` contém os acessos privados a CPUID,
CR0/CR2/CR3/CR4, MSRs e INVLPG. Interrupções, VMM e espaços de endereçamento
consomem esses helpers; o kernel genérico continua sem incluir headers privados.

Somente a CPU de boot está online: ID lógico zero, contagem um. Os IDs e APIs
preparam contratos para o futuro, sem enumerar/iniciar APs, IPIs, estado per-CPU,
TLB shootdown ou escalonamento SMP. Inicialização, IRQs, preempção e estado global
do kernel ainda seguem o contrato de uma CPU. FPU/SIMD permanecem bloqueados em
usuário até que o contexto seja salvo/restaurado em uma etapa futura.

## Validação

`make check-hal-cpu-unit` usa ASan/UBSan e pthreads: folhas CPUID sintéticas e
reais, famílias/modelos, limites de endereço, CAS, wraparound, incremento
concorrente, exclusão mútua, publicação acquire/release e nesting de IRQ simulado.
Não executa inicialização nem registradores privilegiados no host.

`make check-interrupts` exercita também `kernel/hal_cpu_selftest.c` em BIOS e
UEFI: identificação/inicialização reais, atomics, spinlock e preservação de IF
com as instruções reais, incluindo entrada em região já mascarada.
As suítes de VMM, scheduler e modo usuário verificam NX/WP, troca de CR3,
preempção e a política de privilégios preservada.
