# Implemented kernel/user backend: x86-64 PC, Limine, NASM and ELF64.
PLATFORM_DIR := platform/pc
ARCH_CFLAGS := -m64 -mno-red-zone -mgeneral-regs-only
ARCH_ASFLAGS := -f elf64 -g -F dwarf
ARCH_LDFLAGS := -m elf_x86_64
ARCH_KERNEL_CFLAGS := -mcmodel=kernel
KERNEL_LINKER := arch/x86_64/linker.ld
USER_LINKER := user/arch/x86_64/linker.ld
USER_ELF_LINKER := user/arch/x86_64/elf_linker.ld
QEMU := qemu-system-x86_64
QEMUFLAGS := -machine q35 -accel tcg -m 256M -boot d -net none
ARCH_SOURCES := \
    arch/x86_64/asm/entry.asm \
    drivers/serial/uart16550.c \
    arch/x86_64/panic.c \
    arch/x86_64/interrupts.c \
    arch/x86_64/asm/interrupts.asm \
    drivers/keyboard/ps2.c \
    drivers/ps2/controller.c \
    drivers/mouse/ps2.c \
    drivers/mouse/ps2_decode.c \
    platform/pc/power.c \
    platform/pc/acpi_s5.c \
    arch/x86_64/mm/vmm_core.c \
    arch/x86_64/mm/vmm.c \
    arch/x86_64/reset.c \
    platform/pc/power_s5.c \
    arch/x86_64/asm/process_switch.asm \
    arch/x86_64/context.c \
    arch/x86_64/context_core.c \
    arch/x86_64/process_selftest.c \
    arch/x86_64/mm/address_space_core.c \
    arch/x86_64/mm/address_space.c \
    arch/x86_64/asm/user_mode.asm \
    arch/x86_64/executable.c \
    boot/limine/convert.c \
    platform/pc/boot.c \
    platform/pc/acpi.c \
    arch/x86_64/mmio.c \
    drivers/video/framebuffer.c \
    platform/pc/pci_core.c \
    drivers/storage/ata_pio.c \
    drivers/storage/ata_runtime.c \
    drivers/timer/pit.c \
    drivers/rtc/cmos.c \
    arch/x86_64/interrupt_state.c \
    arch/x86_64/descriptors.c \
    arch/x86_64/apic.c \
    arch/x86_64/fault.c \
    platform/pc/pic.c \
    arch/x86_64/cpu.c \
    arch/x86_64/cpu_info.c \
    arch/x86_64/io.c \
    arch/x86_64/syscall_dispatch.c \
    boot/limine/requests.c \
    arch/x86_64/boot_selftest.c \
    platform/pc/pci.c
