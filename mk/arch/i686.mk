# Compiler/linker probe only; no i686 kernel or platform exists.
ARCH_CFLAGS := -m32 -march=i686 -mgeneral-regs-only
ARCH_ASFLAGS := -f elf32 -g -F dwarf
ARCH_LDFLAGS := -m elf_i386
