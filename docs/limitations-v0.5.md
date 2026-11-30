# Limites do NexusOS v0.5

- Backend implementado: x86-64/PC, uma CPU, boot Limine em BIOS/UEFI. ARM64,
  RISC-V e outros kernels recebem erro de build; i686 so possui probe de toolchain.
- Locks e exclusao por IRQ sao locais. Nao ha inicializacao SMP, hotplug ou teardown
  completo de dispositivos. FPU/SIMD/vetores nao possuem contexto de tarefa salvo;
  os programas freestanding usam a politica de registradores gerais existente.
- Aplicativos ELF64 nativos estaticos, ABI INT80 v1; sem compatibilidade Linux,
  linker dinamico ou isolamento equivalente a um sistema de producao completo.
- Drivers existentes: UART, PS/2, ATA PIO, framebuffer, PIT e CMOS. Sem USB, NVMe,
  aceleracao GPU ou rede. PCI enumera mecanismos suportados, sem tornar hardware
  desconhecido operacional. `devices` lista somente instancias registradas.
- Energia: ACPI S5 e reset ACPI/PS2 existentes. Sem suspensao S3 ou hibernacao;
  firmware sem suporte retorna erro e o terminal permanece ativo.
- FAT32 cria nomes ASCII 8.3, sem journal ou reparo automatico. Interrupcoes de
  escrita podem exigir fsck externo. Testes usam discos virtuais descartaveis.
- Terminal: linhas de ate 127 bytes UTF-8 e 16 argumentos; PSF2 ate 4 MiB e 32x64
  pixels. Sem shaping OpenType, bidi ou largura dupla CJK. Configuracoes nao sao
  procuradas em GPT ou particoes estendidas.
- As medicoes de desempenho usam QEMU/TCG e pequenas amostras. Nao sao SLA nem
  throughput de disco fisico. Memoria do convidado e RSS do QEMU sao grandezas
  distintas. O teste prolongado e BIOS, de 10 a 15 minutos, sem alegacao de
  estabilidade indefinida ou soak equivalente em UEFI.

Veja [Arquitetura](architecture.md), [API/ABI](syscall-elf-boundary.md),
[Dispositivos](devices.md) e [Validacao](validation.md). Cada resultado de regressao
pertence a um SHA especifico; reconstrucoes nao herdam automaticamente aprovacao.
