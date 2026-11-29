# Compilacao e futuros portes

## Build atual

O kernel implementado e x86-64/PC. Execute os comandos no Ubuntu/WSL, na raiz:

```sh
make print-build-config
make iso
make iso ARCH=x86_64
make run
make run-uefi
make debug
make debug-uefi
make check-build-unit
make check-gdb
```

`ARCH` tem padrao `x86_64`. `TOOLCHAIN=gcc` seleciona a configuracao existente;
nomes nao implementados falham na leitura do Makefile, antes da compilacao.
`make check-toolchain ARCH=i686` conserva apenas o probe C/Assembly/ELF32.
Qualquer pedido de kernel ou ISO i686 e recusado, inclusive junto do probe.
ARM64/AArch64 e RISC-V tambem sao recusados; nao ha outro backend implementado.

## Fontes, ferramentas e flags

| Arquivo | Responsabilidade |
| --- | --- |
| `toolchain.mk` | Padroes, validacao, politica C freestanding e caminhos do build. |
| `mk/toolchains/gcc.mk` | GCC, NASM, LD, objcopy e prefixo opcional. |
| `mk/kernel.mk` | Fontes genericas do kernel, independentes do backend. |
| `mk/arch/x86_64.mk` | Implementacoes nativas, drivers/plataforma atuais, flags e linker scripts. |
| `arch/x86_64/linker.ld` | Layout do kernel x86-64. |
| `user/arch/x86_64/linker.ld` | Imagens de probes incorporados ao kernel. |
| `user/arch/x86_64/elf_linker.ld` | Programas ELF de usuario. |

O include da arquitetura seleciona automaticamente a lista de fontes e as
opcoes nativas. Objetos derivam do caminho completo da fonte: `kernel/power.c`
e `platform/pc/power.c` possuem objetos distintos. Somente fontes `arch/` recebem
o include privado da arquitetura; kernel, plataforma e drivers usam interfaces
publicas. Os tres linker scripts conservaram o conteudo dos layouts anteriores.

O default usa GCC e Binutils do Ubuntu com flags freestanding. NASM continua
como assembler x86. C mantem ausencia de PIE, stack protector e runtime Linux;
o backend preserva flags de 64 bits, red zone desabilitada, registradores gerais,
modelo de codigo do kernel e emulacao ELF64 do linker.

Um toolchain cruzado ja instalado pode ser selecionado por prefixo:

```sh
make iso CROSS_COMPILE=x86_64-elf-
```

O prefixo afeta GCC, LD e objcopy; NASM permanece separado. `CC`, `AS`, `LD` e
`OBJCOPY` tambem podem ser informados explicitamente. O projeto nao instala nem
valida um compilador cruzado inexistente no ambiente. O teste executado com as
ferramentas nativas nao comprova uma instalacao externa desse toolchain.

## Artefatos e compatibilidade

```text
build/
  include/                      catalogos, Unicode, fontes e versao compartilhados
  tests/                        testes do host
  x86_64/
    config.stamp                ferramentas e flags efetivas
    include/syscall_abi.inc     constantes para Assembly da ABI selecionada
    obj/kernel/                objetos e .d genericos
    obj/arch/x86_64/           objetos e .d nativos
    obj/platform/pc/           objetos e .d da plataforma
    obj/drivers/               objetos e .d de drivers
    obj/boot/limine/            objetos e .d do adaptador de boot
    user/                      objetos, .d, ELF e imagens .bin de usuario
    kernel.elf
    nexusos.iso
  kernel.elf                   copia publica para testes e GDB
  nexusos.iso                  copia publica para ferramentas e testes
  user/*.elf                   copias publicas dos executaveis
```

As copias publicas sao atualizadas pelo conteudo, mesmo se um arquivo antigo
tiver timestamp mais recente. ELF e ISO usados no build vem do diretorio nativo;
objetos antigos em `build/kernel/` e `build/user/` nao entram no link. Apenas os
`.d` dos objetos selecionados e do diretorio de usuario nativo sao incluidos.
Os alvos publicos `build/user/*.bin` tambem podem ser pedidos explicitamente.

O NASM recebe os caminhos dos probes nativos por defines, evitando incorporar
binarios antigos das copias publicas. `scripts/build-iso.sh` usa por padrao
`build/x86_64` como origem; seu terceiro argumento permite informar outra origem.
O caminho de saida de ISOs alternativas continua sendo o segundo argumento.

Para isolar uma compilacao, `BUILD_ROOT` altera a raiz inteira dos artefatos
nativos e das copias; os dados compartilhados gerados continuam em `build/include`:

```sh
make kernel BUILD_ROOT=build/experimento
make iso BUILD_ROOT=build/experimento
make run BUILD_ROOT=build/experimento
```

Os alvos `check-*` usam a raiz padrao `build` e rejeitam `BUILD_ROOT` alternativo,
pois os harnesses de integracao consultam os caminhos publicos conhecidos.
O helper `scripts/kernel.gdb` tambem usa o ELF publico da raiz padrao; ao depurar
uma raiz alternativa manualmente, selecione seu ELF correspondente no GDB.

## Isolamento e testes

Um stamp por diretorio compara ferramentas e flags. Mudancas invalidam objetos
e links; configuracao identica conserva timestamps dos objetos. Alteracoes nos
Makefiles e dependencias de headers tambem recompilam as entradas pertinentes.
Antes do link, `check-elf-arch.py` valida classe, endianidade, versao e maquina
ELF de cada objeto. Exports ELF e entradas de ISO tambem sao validados.

O teste `check-build-unit` executa builds reais em uma raiz temporaria isolada.
Confere o padrao x86-64, os probes de 64/32 bits, recusa de arquiteturas/toolchains,
fontes selecionadas, incremento sem recompilacao desnecessaria e troca de flags.
Introduz um objeto i686 real em um build x86-64 e exige rejeicao antes de alterar
o ELF valido. Tambem verifica exports antigos e headers truncados/incompatíveis.

Falhas de receita eliminam resultados parcialmente escritos. Os testes QEMU e
GDB continuam usando as copias publicas correspondentes aos artefatos nativos.
O runner de subsistemas e os fingerprints de release incluem a nova configuracao
e executaveis nativos. Suites configuradas nao equivalem a testes ja executados;
os resultados efetivos ficam no [CHANGELOG](../CHANGELOG.md).

## Requisitos de um backend ARM64

Escolher a plataforma, firmware e protocolo de entrada antes de anunciar suporte.
Converter o estado recebido para [BootInfo](boot-platform.md), validando mapas,
enderecos, modulos e posse dos payloads. Se usar Device Tree, implementar sua
validacao; a referencia opaca atual nao fornece um parser pronto.

Implementar entrada, estado de CPU, excecoes, mascaramento/restauracao de IRQ,
controladores, temporizador e diagnostico. Definir geometria de memoria, tabelas,
permissoes de execucao, TLB e mapeamentos segundo os contratos da [HAL de memoria](hal-memory.md).
Fornecer contexto e pilhas nativos, ABI de entrada/retorno de usuario, transporte
de syscalls, validacao de ELF e alinhamento da pilha de acordo com o toolchain.

Adicionar configuracoes reais de compiler/assembler/linker, lista de fontes,
linker scripts e validacao do formato ELF. O assembler NASM atual nao deve ser
reutilizado como se gerasse codigo dessa CPU. Selecionar console, entrada e
armazenamento compativeis com a plataforma; operacoes de porta x86 nao podem
ser tratadas como acessos MMIO equivalentes. Energia deve fornecer mecanismos
reais ou retornar UNSUPPORTED, conforme o [contrato de energia](hal-power.md).

## Requisitos de um backend RISC-V

Escolher plataforma, firmware, modo de entrada e conjunto de recursos/ABI usado
pelo compilador. Fornecer bootstrap e conversao BootInfo, traps, controladores de
interrupcoes e fonte de tempo. Implementar paginacao, permissoes, TLB, atomics e
barreiras conforme as interfaces existentes; nao copiar estruturas de pagina,
frames ou instrucoes privadas x86.

Definir contexto e trocas de privilegio, pilhas, transporte de syscalls, retorno
de usuario e loader ELF para a ABI escolhida. Acrescentar toolchain/assembler,
fontes nativas, linker scripts, dispositivos da plataforma e controle de energia.
Os contratos de arquivos, texto e configuracoes devem continuar genericos; os
barramentos do catalogo nao implementam por si novos drivers ou transportes.

## Criterio de suporte

Para ambos os futuros backends, manter nomes e erros das APIs publicas e definir
separadamente a ABI binaria nativa. Criar testes de entrada, memoria, contexto,
syscalls, ELF, arquivos, dispositivos e energia, alem de QEMU/firmware e GDB com
registradores nativos. Adaptar os testes x86 mantendo sua cobertura existente.
Validar formatos e rejeitar objetos estrangeiros antes do link. A receita ISO
atual e especifica de PC/Limine; uma nova plataforma precisa selecionar seu
proprio formato de imagem e procedimento de boot.

Inicializar com uma CPU e explicitar recursos indisponiveis. SMP e estado
FPU/SIMD/vetorial exigem politicas e salvamento/restauracao proprios; os locks
locais e contextos atuais nao comprovam esses recursos. Um novo nome em ARCH
so passa a ser suportado quando suas implementacoes e testes estiverem prontos.
