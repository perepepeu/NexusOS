# HAL de interrupções e exceções

## Fronteiras

| Componente | Responsabilidade |
| --- | --- |
| `hal/interrupts.h` | Estado de interrupções da CPU e API de IRQs lógicas. |
| `hal/irq_controller.h` | Contrato de instalação, reconhecimento, mascaramento e EOI do controlador. |
| `hal/fault.h` | Informações de falha independentes do layout de registradores. |
| `kernel/hal_interrupts.c` | Registro de callbacks, propriedade das linhas e despacho genérico. |
| `arch/x86_64/descriptors.c` | GDT, TSS, IDT, pilhas IST e validação do layout Assembly/C. |
| `arch/x86_64/interrupt_state.c` | CLI/STI, leitura de IF, save/restore e aliases legados. |
| `arch/x86_64/interrupts.c` | Conversão vetor/linha, entrada de syscall, coordenação de IRQ e política de exceções. |
| `arch/x86_64/apic.c` | LAPIC/x2APIC em virtual wire/ExtINT para o PIC. |
| `platform/pc/pic.c` | Remapeamento, máscaras, IRQs espúrias e EOI do PIC. |
| `arch/x86_64/fault.c` | Conversão do frame nativo para `hal_fault_info`. |

Os stubs Assembly continuam em `arch/x86_64/asm/interrupts.asm`, com a mesma
ordem de registradores e IRETQ. O frame e os seletores permanecem privados.

## Estado da CPU

`hal_interrupt_save` devolve um token opaco e mascara IRQs da CPU.
`hal_interrupt_restore` restaura exatamente a habilitação anterior: também
desabilita quando o token representa uma região mascarada, mesmo se alguém
habilitou IRQs no intervalo. Não restaura outros flags da CPU. Tokens não
podem ser inventados, alterados ou reutilizados fora de sua região.

`hal_interrupt_enable`, `hal_interrupt_disable` e `hal_interrupts_enabled`
operam no estado local da CPU. `irq_save`/`irq_restore` continuam como aliases
para os chamadores existentes. Interrupções não mascaráveis não são bloqueadas
por essas operações. O contrato do kernel continua sendo de uma CPU.

## Registro e despacho

As linhas são identificadores lógicos do controlador, não vetores da CPU.
O backend atual oferece 16 linhas; o armazenamento genérico admite até 256.
O controlador é instalado uma vez no boot, com IRQs da CPU mascaradas.

`hal_irq_register(line, callback, context)` admite um proprietário por linha;
rejeita duplicatas, callbacks nulos e linhas inexistentes. Não desmascara a
linha. O contexto deve continuar válido até a remoção.
`hal_irq_unregister` exige o mesmo callback e contexto e mascara a linha antes
de remover. Se o mascaramento falhar, conserva o registro. Registro e remoção
não são permitidos durante um callback nem em NMI.

O teclado PS/2 registra a linha 1 antes de desmascará-la. O timer registra a
linha 0 durante o boot. `hal_irq_mask` altera a máscara pelo controlador.
Os adaptadores `interrupts_enable_irq`/`interrupts_disable_irq` permanecem
compatíveis com os chamadores anteriores.

O backend da CPU chama `hal_irq_dispatch` com IF desabilitado. A HAL faz:

1. `begin`: reconhece a requisição ou identifica uma IRQ espúria.
2. Callback registrado, quando existir. Ele não pode dormir, fazer yield ou
   habilitar interrupções. Pode mascarar uma linha, mas não alterar registros.
3. `end`: conclui EOI, inclusive quando uma IRQ real não tem callback.

Uma requisição espúria não chega ao callback nem recebe o EOI normal. O PIC
trata IRQ7 sem EOI e IRQ15 espúria com EOI somente no mestre. IRQs reais do
escravo recebem EOI no escravo antes do mestre. O vetor LAPIC espúrio 255
continua sem EOI. As IRQs continuam entregues pelo PIC; não foi implementado
um novo backend IOAPIC ou um timer LAPIC.

O callback do timer atualiza ticks e estado do escalonador. A preempção é
solicitada pelo backend da CPU somente depois que o despacho retorna, portanto
depois do EOI. Isso permite que a tarefa escolhida habilite IRQs com segurança.

## Falhas e diagnóstico

`hal_fault_info` fornece categoria, nome, código/detalhe do backend, IP, SP,
flags, origem, acesso e endereço quando válido. `native_context` é emprestado,
válido apenas durante o tratamento; somente o backend correspondente pode
interpretá-lo. Não é um frame de registradores público nem deve ser persistido.
CR2 só aparece como endereço válido de falha de página.

NMI, Double Fault e Machine Check são críticos mesmo quando interrompem modo
usuário: não são convertidos em encerramento de processo. Double Fault usa
IST1 e NMI usa IST2, cada um com pilha dedicada de 16 KiB; o frame completo é
validado dentro da pilha esperada. As demais falhas de usuário mantêm o caminho
de encerramento e limpeza do processo, preservando o frame nativo no backend.

Panic continua fatal, com código, registros, RIP/RSP/RFLAGS, CR2, decodificação
de page fault, PID/TID e parada da CPU. O diagnóstico x86 interpreta o contexto
opaco; o cabeçalho público de panic recebe somente a representação genérica.

## Validação e próximo passo

`make check-hal-interrupts-unit` testa ownership, limites, alteração de handlers
durante despacho, falha de mascaramento, ordem de EOI, IRQ7/IRQ15, máscaras e
cascata do PIC com I/O simulado e conversão das 32 exceções em metadados.
Usa ASan/UBSan. `make check-interrupts` testa tabelas, registro/remoção reais,
save/restore, espúrias, INT3, registradores e Double Fault em BIOS/UEFI.
`make check-nmi` injeta NMI via QMP e confirma IST, panic fatal e ausência de
reset/desligamento. A configuracao de release possui 27 suites, incluindo NMI. Os resultados
da ISO publicada ficam nas [notas da v0.5](releases/v0.5.md).

A etapa 5 separou a programação do PIT do setup do PIC. O controlador mantém
as linhas mascaradas até que a fonte e seu handler estejam prontos. O contador
lógico, o tempo monotônico e o calendário estão descritos em `hal-time.md`.
