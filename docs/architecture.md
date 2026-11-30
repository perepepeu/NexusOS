# Arquitetura do NexusOS v0.5

O NexusOS separa politicas do kernel, contratos HAL, mecanismos da CPU,
plataforma, drivers e protocolo de boot. O backend implementado e x86-64/PC.
A organizacao prepara futuras implementacoes; nao anuncia outro porte.

| Camada | Responsabilidade | Guia |
| --- | --- | --- |
| boot/limine | Converter e validar respostas do bootloader em BootInfo | [Boot e plataforma](boot-platform.md) |
| kernel | Memoria, processos, arquivos, executaveis, terminal, texto e configuracoes | [Subsistemas](subsystems.md) |
| hal/include/hal | Tipos e contratos publicos, erros e capacidades | Guias HAL abaixo |
| arch/x86_64 | CPU, tabelas, traps, contexto, paginacao, transporte de syscalls e reset | [Organizacao](source-layout.md) |
| platform/pc | Firmware ACPI, PIC, descoberta PCI e energia PC | [Dispositivos](devices.md) |
| drivers | Protocolos UART, PS/2, ATA PIO, framebuffer, PIT e CMOS | [Desenvolvimento de drivers](driver-development.md) |
| user | Aplicativos freestanding e wrappers de API, com transporte nativo isolado | [API e ABI](syscall-elf-boundary.md) |

## Inicializacao e posse

O adaptador publica um snapshot BootInfo validado. O kernel inicia console,
CPU/interrupcoes e plataforma, confirma tempo, prepara memoria e processos,
monta volumes e registra dispositivos antes de entregar o terminal. A ordem
concreta permanece em `kernel/main.c`; IRQs e capacidades precisam estar prontas
antes de operacoes bloqueantes e de energia.

Metadados de boot sao copiados; payloads de modulos e framebuffer permanecem
emprestados e reservados. Memoria distingue frames possuidos de emprestados.
Contextos e espacos de enderecamento sao opacos para consumidores genericos.
O catalogo de dispositivos fornece snapshots e IDs estaveis durante o boot.

## Contratos HAL

- [CPU, tipos, barreiras e sincronizacao](hal-cpu.md).
- [Interrupcoes, registro de IRQs e informacoes de falha](hal-interrupts.md).
- [Tempo monotono, ticks logicos e calendario](hal-time.md).
- [Memoria, permissoes, espacos de enderecamento e posse](hal-memory.md).
- [Contexto, pilhas e transicoes de usuario](hal-context.md).
- [Energia, sincronizacao antes de reset/S5 e repouso](hal-power.md).
- [Dispositivos, erros, portas e MMIO](devices.md).

O kernel generico nao acessa frames de registradores privados nem estruturas
Limine. Drivers usam interfaces publicas. Instrucoes de CPU pertencem a arch;
portas e MMIO nao devem aparecer nos subsistemas de arquivos, texto e configuracao.
As protecoes de fonte e objetos sao descritas em [Validacao](validation.md).

## ABI e build

A ABI v1 x86-64 continua com INT80, servicos 0..17, argumentos e resultados
preservados. A API C e independente do transporte; executaveis continuam ELF64
nativos, estaticos, com buffers de usuario validados e permissoes W^X.
Isso nao significa compatibilidade binaria Linux ou entre CPUs.

`mk/kernel.mk` lista fontes comuns; `mk/arch/x86_64.mk` seleciona mecanismos,
flags, plataforma e linkers. Objetos e dependencias ficam em `build/x86_64`.
Os caminhos publicos sao copias, nunca entradas de link. Veja
[Compilacao e futuros portes](build-portability.md) e [Limites](limitations-v0.5.md).
