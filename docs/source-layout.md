# Organização do código-fonte

A v0.5 separa o kernel generico dos backends de arquitetura, plataforma e boot.
Veja a [visao geral](architecture.md), os contratos HAL e o [guia de drivers](driver-development.md).

| Diretório | Responsabilidade |
| --- | --- |
| `kernel/` | Políticas e subsistemas compartilhados: PMM, heap, runtime de processos e Round Robin, VFS, FAT32, shell, texto, fontes, renderizador e internacionalização. |
| `kernel/include/` | Interfaces compartilhadas; `io.h` é um adaptador de inclusão para a HAL. |
| `hal/include/hal/` | Contratos públicos de I/O, estado de interrupções, espera e injeção controlada de falhas. Nenhuma instrução privilegiada inline. |
| `arch/x86_64/` | Implementação de CPU, interrupções, diagnóstico, mecanismo de contexto, autotestes nativos e despacho da ABI. |
| `arch/x86_64/asm/` | Entrada, stubs, troca de contexto e probes de modo usuário do kernel. |
| `arch/x86_64/mm/` | Paginação e espaços de endereçamento dependentes das tabelas x86-64. |
| `arch/x86_64/include/arch/` | Estruturas privadas, incluindo o layout binário do frame de interrupção. |
| `platform/pc/` | Inicializacao PIC/PIT, descoberta ACPI, energia e mecanismo de configuracao PCI da plataforma PC. |
| `drivers/` | UART 16550, protocolo PS/2, ATA PIO, adaptador de framebuffer e RTC CMOS, organizados por classe. |
| `boot/limine/` | Requests, revisao do protocolo e conversao de respostas em BootInfo; headers Limine privados do adaptador. |
| `user/arch/x86_64/asm/` | Entrada e testes Assembly da ABI dos executáveis de usuário. |
| `user/arch/x86_64/include/` | Transporte INT80 e helpers nativos dos wrappers publicos de usuario. |

## Dependências

Entrada PS/2 compartilha portas e despacho em `drivers/ps2/controller.c`.
Protocolos ficam em `drivers/keyboard/` e `drivers/mouse/`; fila e eventos
de mouse independentes do transporte ficam em `kernel/mouse_core.c`.
Veja o [guia de mouse](mouse.md).

- O kernel e os drivers consomem interfaces públicas da HAL, do boot e da
  plataforma; não incluem `arch/*` nem recebem o diretório privado da arquitetura
  nas flags de compilação. Apenas objetos da arquitetura recebem esse include.
- Os backends de arquitetura implementam os contratos compartilhados. Podem
  consumir serviços genéricos de memória, processos, logs e configuração.
- O runtime ATA usa `platform_pci_read`/`platform_pci_enable_io`; endereçamento
  e portas PCI ficam no backend PC. As operações de bloco continuam em `block.h`.
- O frame público de interrupção é opaco. Somente arquitetura e dispatcher da
  ABI acessam seus registradores. Os números e argumentos das syscalls continuam
  iguais aos da v0.4.5.
- O boot converte o estado do Limine em `boot_prepare`; `kernel/main.c` consome
  somente BootInfo e mantem a sequencia de inicializacao. Metadados sao copiados;
  payloads de modulos e framebuffer permanecem reservados e emprestados.
- `irq_save` mascara interrupções e retorna o estado anterior; `irq_restore`
  restaura exatamente a habilitação anterior. Isso preserva o contrato de uma CPU.
  `hal_wait_interrupt` exige IRQs habilitadas; `hal_enable_and_wait` habilita e
  espera sem janela entre as duas instruções. Não há promessa de sincronização SMP.
  Identificação, inicialização, atomics e locks estão descritos em `hal-cpu.md`.
  Registro de IRQs, controladores e exceções estão descritos em `hal-interrupts.md`.
  Fontes periódicas, tempo lógico e calendário estão descritos em `hal-time.md`.
  Frames, paginas, permissoes e espacos opacos estao descritos em `hal-memory.md`.
  Pilhas, contextos e transicoes de usuario estao descritos em [HAL de contexto](hal-context.md).
  Despacho, formatos executaveis e contratos publicos em [API e ABI](syscall-elf-boundary.md).
  Entrada generica, firmware e inicializacao PC em [BootInfo e plataforma](boot-platform.md).
  Catalogo, erros, MMIO e fronteiras dos drivers em [Dispositivos](devices.md).
  Sincronizacao antes de energia, reset, S5 e repouso em [HAL de energia](hal-power.md).
- Injeções de falha usam `hal/selftest.h` somente para diagnóstico confiável.
  Consultas de IF antes duplicadas no VFS, FAT32 e armazenamento usam a mesma HAL.

`make check-source-layout` impede includes privados de arquitetura e instruções
Assembly de CPU nos diretórios compartilhados. Também rejeita arquivos `.asm`
nesses diretórios. A verificação faz parte de `make kernel`. A fila do teclado
usa a barreira de compilador da HAL. A protecao de VFS, RAMFS, FAT32, texto,
fontes, configuracoes e dispositivos tambem rejeita chamadas diretas a portas
e MMIO; aliases de preservacao de IRQ permanecem publicos. Veja a
[matriz de preservacao](subsystems.md) e `make check-subsystems`.

## Limites desta etapa

A separação preserva o backend atual. A politica e o runtime de processos sao
genericos; a troca fisica e as transicoes de usuario ficam no backend. GDT/IDT,
PIC/APIC, despacho de IRQs, temporizador e calendario ja tem modulos proprios.
Syscalls usam argumentos/resultados genericos; validacao e stack ELF dependentes
da arquitetura ficam no backend. A entrada de boot usa BootInfo independente do
protocolo; respostas Limine ficam somente no adaptador. Drivers possuem catalogo
e erros comuns; PCI fica na plataforma, PS/2 fisico no driver e entrada no kernel.
Energia separa politica no kernel, gateway HAL, S5 na plataforma e reset na arquitetura.
O console recebe modo de video generico. A memoria usa geometria publica e espacos opacos;
a ABI publica x86 e preservada.
Isso nao comprova portabilidade atual para outra CPU.

Os caminhos publicos dos artefatos foram preservados como copias. Os fontes
comuns ficam em `mk/kernel.mk`; `mk/arch/x86_64.mk` seleciona implementacoes,
flags, plataforma e linker scripts. Objetos e dependencias usam caminhos
completos sob `build/x86_64/obj/`, sem reutilizar `build/kernel/*.o` ou seus `.d`.
Unicode, fontes e catalogos mantem seus diretorios e geradores compartilhados;
o include de ABI e os binarios incorporados ficam no diretorio da arquitetura.

Os linker scripts ficam em `arch/x86_64/linker.ld` e
`user/arch/x86_64/{linker,elf_linker}.ld`, com os layouts anteriores preservados.
Veja [Compilacao e futuros portes](build-portability.md). O runtime generico de
processos gera `build/x86_64/obj/kernel/process.o`; nomes de objeto derivados
do caminho da fonte evitam colisoes entre kernel e implementacoes nativas.
