include toolchain.mk

.DEFAULT_GOAL := iso
QEMU := qemu-system-x86_64
QEMUFLAGS := -machine q35 -accel tcg -m 256M -boot d -net none
OVMF ?= /usr/share/OVMF/OVMF_CODE_4M.fd
DISPLAY_BACKEND ?= gtk
KERNEL_OBJECTS := build/kernel/entry.o build/kernel/main.o build/kernel/console.o build/kernel/serial.o build/kernel/log.o build/kernel/panic.o build/kernel/interrupts.o build/kernel/interrupt_stubs.o build/kernel/keyboard.o build/kernel/terminal.o build/kernel/power.o build/kernel/acpi_s5.o build/kernel/memory.o build/kernel/pmm_core.o build/kernel/pmm.o build/kernel/vmm_core.o build/kernel/vmm.o build/kernel/heap_core.o build/kernel/heap.o build/kernel/devices.o build/kernel/power_policy.o build/kernel/hal_power.o build/kernel/machine_reset.o build/kernel/power_s5.o

KERNEL_OBJECTS += build/kernel/memtest.o
KERNEL_OBJECTS += build/kernel/process_core.o build/kernel/process_runtime.o build/kernel/process_switch.o
KERNEL_OBJECTS += build/kernel/context.o build/kernel/context_core.o build/kernel/hal_context.o build/kernel/process_selftest.o
KERNEL_OBJECTS += build/kernel/runtime.o
KERNEL_OBJECTS += build/kernel/keyboard_scan.o build/kernel/keyboard_layout.o
KERNEL_OBJECTS += build/kernel/utf8.o build/kernel/keyboard_text.o
KERNEL_OBJECTS += build/kernel/font.o
KERNEL_OBJECTS += build/kernel/table_format.o build/kernel/table.o
KERNEL_OBJECTS += build/kernel/terminal_view.o
KERNEL_OBJECTS += build/kernel/shell.o build/kernel/i18n.o
KERNEL_OBJECTS += build/kernel/grapheme.o
KERNEL_OBJECTS += build/kernel/psf2.o build/kernel/renderer.o
KERNEL_OBJECTS += build/kernel/settings_core.o
KERNEL_OBJECTS += build/kernel/font_file.o
KERNEL_OBJECTS += build/kernel/settings_runtime.o
KERNEL_OBJECTS += build/kernel/ui.o
KERNEL_OBJECTS += build/kernel/completion.o

.PHONY: check-settings-unit
check-settings-unit: build/include/messages.h build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/settings_test.c kernel/settings_core.c kernel/table_format.c kernel/grapheme.c kernel/utf8.c -o build/tests/settings
	build/tests/settings

.PHONY: check-renderer-unit
check-renderer-unit: build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/renderer_test.c kernel/renderer.c kernel/psf2.c kernel/font.c kernel/grapheme.c kernel/utf8.c -o build/tests/renderer
	build/tests/renderer

build/include/unicode.inc: unicode/17.0.0/*.txt scripts/gen-unicode.py
	python3 scripts/gen-unicode.py
build/kernel/grapheme.o: build/include/unicode.inc
.PHONY: check-grapheme-unit
check-grapheme-unit: build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/grapheme_test.c kernel/grapheme.c kernel/utf8.c -o build/tests/grapheme
	build/tests/grapheme

build/include/messages.h build/include/messages.inc build/include/commands.inc &: locales/en-US.json locales/pt-BR.json locales/commands.tsv locales/options.tsv scripts/gen-catalog.py
	python3 scripts/gen-catalog.py
build/kernel/shell.o build/kernel/i18n.o: build/include/messages.h build/include/messages.inc build/include/commands.inc
$(KERNEL_OBJECTS): build/include/messages.h

.PHONY: check-shell-unit
check-shell-unit: build/include/messages.h build/include/messages.inc build/include/commands.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/shell_test.c kernel/shell.c kernel/i18n.c -o build/tests/shell
	build/tests/shell

build/include/terminus_font.inc: fonts/terminus/ter-u16n.bdf scripts/gen-font.py
	python3 scripts/gen-font.py $< $@
build/kernel/font.o: build/include/terminus_font.inc
KERNEL_OBJECTS += build/kernel/resource_core.o build/kernel/process_resources.o
KERNEL_OBJECTS += build/kernel/address_space_core.o build/kernel/address_space.o
KERNEL_OBJECTS += build/kernel/user_mode.o
KERNEL_OBJECTS += build/kernel/syscall.o
KERNEL_OBJECTS += build/kernel/syscall_fs.o
KERNEL_OBJECTS += build/kernel/fs_syscall_test.o
KERNEL_OBJECTS += build/kernel/fs_disk_test.o
KERNEL_OBJECTS += build/kernel/elf64.o
KERNEL_OBJECTS += build/kernel/syscall_services.o build/kernel/executable.o
KERNEL_OBJECTS += build/kernel/boot_info.o build/kernel/boot_convert.o build/kernel/platform_boot.o build/kernel/platform_acpi.o
KERNEL_OBJECTS += build/kernel/hal_device.o build/kernel/mmio.o build/kernel/video.o build/kernel/framebuffer.o build/kernel/keyboard_runtime.o build/kernel/pci_core.o
KERNEL_OBJECTS += build/kernel/elf_file.o
KERNEL_OBJECTS += build/kernel/programs.o
KERNEL_OBJECTS += build/kernel/monitor.o
KERNEL_OBJECTS += build/kernel/block.o
KERNEL_OBJECTS += build/kernel/ata_core.o build/kernel/storage.o
KERNEL_OBJECTS += build/kernel/storage_test.o
KERNEL_OBJECTS += build/kernel/vfs_core.o build/kernel/ramfs.o
KERNEL_OBJECTS += build/kernel/vfs.o build/kernel/vfs_terminal.o build/kernel/vfs_test.o
KERNEL_OBJECTS += build/kernel/bootfs_core.o build/kernel/bootfs.o
KERNEL_OBJECTS += build/kernel/fat32.o
KERNEL_OBJECTS += build/kernel/fat32_write.o
KERNEL_OBJECTS += build/kernel/fat32_runtime.o
KERNEL_OBJECTS += build/kernel/fat32_clock.o
KERNEL_OBJECTS += build/kernel/fat32_write_selftest.o
KERNEL_OBJECTS += build/kernel/hal_memory.o build/kernel/hal_memory_selftest.o
KERNEL_OBJECTS += build/kernel/time_core.o build/kernel/hal_timer.o build/kernel/timer.o build/kernel/calendar.o build/kernel/hal_time_selftest.o build/kernel/pit.o build/kernel/cmos.o
KERNEL_OBJECTS += build/kernel/hal_interrupts.o build/kernel/interrupt_state.o build/kernel/descriptors.o build/kernel/apic.o build/kernel/fault.o build/kernel/pic.o
KERNEL_OBJECTS += build/kernel/hal_cpu.o build/kernel/hal_cpu_info.o build/kernel/hal_cpu_selftest.o
KERNEL_OBJECTS += build/kernel/hal_io.o build/kernel/syscall_dispatch.o build/kernel/boot_requests.o build/kernel/boot_selftest.o build/kernel/platform_pci.o

.PHONY: check-toolchain
check-toolchain:
	bash scripts/check-toolchain.sh "$(CC)" "$(AS)" "$(LD)" "$(ARCH)" "$(CFLAGS)" "$(ASFLAGS)" "$(LDFLAGS)"

.PHONY: setup-limine kernel iso run run-uefi check-kernel check-kernel-arch
setup-limine:
	bash scripts/setup-limine.sh

KERNEL_CFLAGS := $(CFLAGS) -mcmodel=kernel -fno-asynchronous-unwind-tables -fno-unwind-tables -O2 -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include -MMD -MP

kernel: check-source-layout build/kernel.elf

check-kernel-arch:
	@test "$(ARCH)" = x86_64 || { echo "O kernel inicial suporta apenas ARCH=x86_64."; exit 1; }

build/include/version.h: VERSION Makefile
	mkdir -p $(@D)
	printf '#define NEXUS_VERSION "%s"\n' "$$(tr -d '\r\n' < VERSION)" > $@

build/kernel/%.o: kernel/%.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/entry.o: arch/x86_64/asm/entry.asm toolchain.mk Makefile | check-kernel-arch
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) $< -o $@

build/kernel/interrupt_stubs.o: arch/x86_64/asm/interrupts.asm toolchain.mk Makefile | check-kernel-arch
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) $< -o $@

build/kernel/process_switch.o: arch/x86_64/asm/process_switch.asm toolchain.mk Makefile | check-kernel-arch
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) $< -o $@

build/include/syscall_abi.inc: kernel/include/syscall_abi.h scripts/gen-syscall-abi.py
	mkdir -p $(@D)
	python3 scripts/gen-syscall-abi.py $< $@

USER_CFLAGS := -std=c11 -ffreestanding -fno-stack-protector -fno-pie -fno-pic -fno-asynchronous-unwind-tables -fno-unwind-tables -m64 -mno-red-zone -mgeneral-regs-only -Os -Wall -Wextra -Werror -Iuser/include -Iuser/arch/x86_64/include -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include

build/user/%.o: user/%.c user/include/syscall.h user/include/syscall_transport.h user/arch/x86_64/include/arch/syscall_transport.h kernel/include/syscall_abi.h Makefile
	mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -c $< -o $@

build/user/elf_start.o: user/arch/x86_64/asm/elf_start.asm build/include/syscall_abi.inc Makefile
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) -Ibuild/include/ $< -o $@

build/user/elf_alpha.o build/user/elf_beta.o build/user/elf_fault.o build/user/elf_busy.o: user/include/elf_runtime.h

build/user/alpha.elf: build/user/elf_alpha.o build/user/elf_start.o user/elf_linker.ld
	$(LD) -nostdlib -m elf_x86_64 -z max-page-size=0x1000 -T user/elf_linker.ld build/user/elf_start.o build/user/elf_alpha.o -o $@

build/user/beta.elf: build/user/elf_beta.o build/user/elf_start.o user/elf_linker.ld
	$(LD) -nostdlib -m elf_x86_64 -z max-page-size=0x1000 -T user/elf_linker.ld build/user/elf_start.o build/user/elf_beta.o -o $@

build/user/fault.elf: build/user/elf_fault.o build/user/elf_start.o user/elf_linker.ld
	$(LD) -nostdlib -m elf_x86_64 -z max-page-size=0x1000 -T user/elf_linker.ld build/user/elf_start.o build/user/elf_fault.o -o $@

build/user/busy.elf: build/user/elf_busy.o build/user/elf_start.o user/elf_linker.ld
	$(LD) -nostdlib -m elf_x86_64 -z max-page-size=0x1000 -T user/elf_linker.ld build/user/elf_start.o build/user/elf_busy.o -o $@

build/user/fsio.elf: build/user/elf_fsio.o build/user/elf_start.o user/elf_linker.ld
	$(LD) -nostdlib -m elf_x86_64 -z max-page-size=0x1000 -T user/elf_linker.ld build/user/elf_start.o build/user/elf_fsio.o -o $@

build/user/hold.elf: build/user/elf_fshold.o build/user/elf_start.o user/elf_linker.ld
	$(LD) -nostdlib -m elf_x86_64 -z max-page-size=0x1000 -T user/elf_linker.ld build/user/elf_start.o build/user/elf_fshold.o -o $@

build/user/fsfault.elf: build/user/elf_fsfault.o build/user/elf_start.o user/elf_linker.ld
	$(LD) -nostdlib -m elf_x86_64 -z max-page-size=0x1000 -T user/elf_linker.ld build/user/elf_start.o build/user/elf_fsfault.o -o $@

build/user/syscall_registers.o: user/arch/x86_64/asm/syscall_registers.asm build/include/syscall_abi.inc Makefile
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) -Ibuild/include/ $< -o $@

build/user/syscall-test.elf: build/user/syscall_test.o build/user/syscall_registers.o user/linker.ld
	$(LD) -nostdlib -m elf_x86_64 -T user/linker.ld build/user/syscall_test.o build/user/syscall_registers.o -o $@

build/user/syscall-test.bin: build/user/syscall-test.elf
	objcopy -O binary $< $@

build/user/read-test.elf: build/user/read_test.o user/linker.ld
	$(LD) -nostdlib -m elf_x86_64 -T user/linker.ld build/user/read_test.o -o $@

build/user/read-test.bin: build/user/read-test.elf
	objcopy -O binary $< $@

build/kernel/user_mode.o: arch/x86_64/asm/user_mode.asm toolchain.mk Makefile build/include/syscall_abi.inc build/user/syscall-test.bin build/user/read-test.bin | check-kernel-arch
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) -Ibuild/include/ $< -o $@

build/kernel.elf: $(KERNEL_OBJECTS) kernel/linker.ld | check-kernel-arch
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T kernel/linker.ld $(KERNEL_OBJECTS) -o $@

iso: kernel setup-limine build/user/alpha.elf build/user/beta.elf build/user/fault.elf build/user/busy.elf
	bash scripts/build-iso.sh

run: iso
	$(QEMU) $(QEMUFLAGS) -cdrom build/nexusos.iso -display $(DISPLAY_BACKEND) -serial mon:stdio

run-uefi: iso
	$(QEMU) $(QEMUFLAGS) -cdrom build/nexusos.iso -display $(DISPLAY_BACKEND) -serial mon:stdio -drive if=pflash,format=raw,readonly=on,file=$(OVMF)

.PHONY: debug debug-uefi gdb check-gdb
debug: iso
	$(QEMU) $(QEMUFLAGS) -cdrom build/nexusos.iso -display $(DISPLAY_BACKEND) -serial mon:stdio -S -gdb tcp:127.0.0.1:1234
debug-uefi: iso
	$(QEMU) $(QEMUFLAGS) -cdrom build/nexusos.iso -display $(DISPLAY_BACKEND) -serial mon:stdio -drive if=pflash,format=raw,readonly=on,file=$(OVMF) -S -gdb tcp:127.0.0.1:1234
gdb:
	gdb -x scripts/kernel.gdb
check-gdb: iso
	python3 scripts/check-gdb.py

check-kernel: iso
	python3 scripts/check-kernel.py

.PHONY: check-errors
check-errors: iso
	python3 scripts/check-kernel.py --errors

.PHONY: check-interrupts
check-interrupts: iso
	python3 scripts/check-kernel.py --interrupts

.PHONY: check-keyboard
check-keyboard: iso check-keyboard-unit
	python3 scripts/check-kernel.py --keyboard

.PHONY: check-keyboard-unit
check-keyboard-unit: build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/keyboard_test.c kernel/grapheme.c kernel/keyboard_scan.c kernel/keyboard_layout.c kernel/keyboard_text.c kernel/utf8.c -o build/tests/keyboard
	build/tests/keyboard

.PHONY: check-utf8-unit
check-utf8-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/utf8_test.c kernel/utf8.c -o build/tests/utf8
	build/tests/utf8

.PHONY: check-keyboard-layouts
check-keyboard-layouts: iso check-keyboard-unit check-utf8-unit check-console-unit
	python3 scripts/check-keyboard-layouts.py

.PHONY: check-terminal
check-terminal: iso check-console-unit check-terminal-view-unit check-table-unit
	python3 scripts/check-kernel.py --terminal

.PHONY: check-power check-acpi
check-acpi:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/acpi_s5_test.c platform/pc/acpi_s5.c -o build/tests/acpi-s5
	build/tests/acpi-s5

check-power: iso check-acpi
	python3 scripts/check-power.py

.PHONY: check-memory check-memory-unit
check-memory-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/memory_test.c kernel/memory.c boot/limine/convert.c -o build/tests/memory
	build/tests/memory

check-memory: iso check-memory-unit
	python3 scripts/check-kernel.py --memory

.PHONY: check-pmm check-pmm-unit
check-pmm-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/pmm_test.c kernel/pmm_core.c kernel/memory.c boot/limine/convert.c -o build/tests/pmm
	build/tests/pmm

check-pmm: iso check-pmm-unit
	python3 scripts/check-kernel.py --pmm

.PHONY: check-vmm check-vmm-unit
check-vmm-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Iarch/x86_64/include tests/vmm_test.c arch/x86_64/mm/vmm_core.c -o build/tests/vmm
	build/tests/vmm

check-vmm: iso check-vmm-unit
	python3 scripts/check-kernel.py --vmm

.PHONY: check-heap check-heap-unit
check-heap-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/heap_test.c kernel/heap_core.c -o build/tests/heap
	build/tests/heap

check-heap: iso check-heap-unit
	python3 scripts/check-kernel.py --heap

.PHONY: check-access
check-access: iso check-heap-unit
	python3 scripts/check-kernel.py --access

.PHONY: check-memtest
check-memtest: iso
	python3 scripts/check-kernel.py --memtest

.PHONY: check-processes check-processes-unit
check-processes-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/process_test.c kernel/process_core.c -o build/tests/process
	build/tests/process

check-processes: iso check-processes-unit check-resources-unit
	python3 scripts/check-kernel.py --processes

.PHONY: check-resources-unit
check-resources-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/resource_test.c kernel/resource_core.c -o build/tests/resources
	build/tests/resources

.PHONY: check-scheduler check-scheduler-unit
check-scheduler-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/scheduler_test.c kernel/process_core.c -o build/tests/scheduler
	build/tests/scheduler

check-scheduler: iso check-scheduler-unit check-processes-unit check-resources-unit
	python3 scripts/check-kernel.py --scheduler

.PHONY: check-address-space-unit
check-address-space-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Iarch/x86_64/include tests/address_space_test.c arch/x86_64/mm/address_space_core.c kernel/hal_memory.c tests/host/memory_interrupts.c -o build/tests/address-space
	build/tests/address-space

.PHONY: check-user
check-user: iso check-address-space-unit
	python3 scripts/check-kernel.py --user

.PHONY: check-syscalls
check-syscalls: iso check-address-space-unit
	python3 scripts/check-kernel.py --syscalls

.PHONY: check-elf-unit
check-elf-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/elf64_test.c kernel/elf64.c arch/x86_64/executable.c arch/x86_64/mm/address_space_core.c kernel/hal_memory.c tests/host/memory_interrupts.c -Iarch/x86_64/include -o build/tests/elf64
	build/tests/elf64

.PHONY: check-elf
check-elf: iso check-elf-unit
	python3 scripts/check-kernel.py --elf

.PHONY: check-monitor-unit
check-monitor-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/monitor_test.c kernel/monitor.c -o build/tests/monitor
	build/tests/monitor

.PHONY: check-table-unit
check-table-unit: build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/table_test.c kernel/table_format.c kernel/grapheme.c kernel/utf8.c -o build/tests/table
	build/tests/table

.PHONY: check-terminal-view-unit
check-terminal-view-unit: build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/terminal_view_test.c kernel/terminal_view.c kernel/grapheme.c kernel/utf8.c -o build/tests/terminal-view
	build/tests/terminal-view

.PHONY: check-terminal-ui
check-terminal-ui: iso check-console-unit check-table-unit check-terminal-view-unit
	python3 scripts/check-terminal-ui.py

.PHONY: check-runtime-unit
check-runtime-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-builtin -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Dmemset=nexus_memset -Dmemcpy=nexus_memcpy -Dmemmove=nexus_memmove -Dmemcmp=nexus_memcmp -Dstrlen=nexus_strlen -Dstrcmp=nexus_strcmp -Dstrncmp=nexus_strncmp -Dstrcpy=nexus_strcpy -Dstrncpy=nexus_strncpy tests/runtime_test.c kernel/runtime.c -o build/tests/runtime
	build/tests/runtime

.PHONY: check-fs-syscalls
check-fs-syscalls: iso build/user/fsio.elf
	python3 scripts/check-fs-syscalls.py

.PHONY: check-fs-integration
check-fs-integration: iso build/user/fsio.elf build/user/hold.elf build/user/fsfault.elf check-vfs-unit check-elf-unit check-fat32-write-unit
	python3 scripts/check-fs-integration.py

.PHONY: check-fat32-write-unit
check-fat32-write-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/fat32_write_test.c kernel/fat32.c kernel/fat32_write.c kernel/vfs_core.c kernel/block.c -o build/tests/fat32-write
	build/tests/fat32-write

.PHONY: check-fat32-write
check-fat32-write: iso check-fat32-write-unit check-fat32-unit check-vfs-unit
	python3 scripts/check-fat32-write.py

.PHONY: check-fat32-unit
check-fat32-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/fat32_test.c kernel/fat32.c kernel/fat32_write.c kernel/vfs_core.c kernel/block.c -o build/tests/fat32
	build/tests/fat32

.PHONY: check-fat32
check-fat32: iso check-fat32-unit
	python3 scripts/check-fat32.py

.PHONY: check-ramfs-unit
check-ramfs-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/ramfs_boot_test.c kernel/vfs_core.c kernel/ramfs.c -o build/tests/ramfs-boot
	build/tests/ramfs-boot

.PHONY: check-bootfs-unit
check-bootfs-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/bootfs_test.c kernel/bootfs_core.c kernel/vfs_core.c kernel/ramfs.c -o build/tests/bootfs
	build/tests/bootfs

.PHONY: check-ramfs
check-ramfs: iso check-ramfs-unit check-bootfs-unit check-vfs-unit
	python3 scripts/check-ramfs.py

.PHONY: check-vfs-unit
check-vfs-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/vfs_test.c kernel/vfs_core.c kernel/ramfs.c -o build/tests/vfs
	build/tests/vfs

.PHONY: check-vfs
check-vfs: iso check-vfs-unit
	python3 scripts/check-vfs.py

.PHONY: check-block-unit
check-block-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/block_test.c kernel/block.c -o build/tests/block
	build/tests/block

.PHONY: check-ata-unit
check-ata-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include tests/ata_test.c drivers/storage/ata_pio.c -o build/tests/ata
	build/tests/ata

.PHONY: check-storage
check-storage: iso check-block-unit check-ata-unit
	python3 scripts/check-storage.py

.PHONY: check-console-unit
check-console-unit: build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Itests/host -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/console_test.c kernel/console.c kernel/video.c drivers/video/framebuffer.c kernel/hal_device.c tests/host/memory_interrupts.c kernel/utf8.c kernel/font.c kernel/psf2.c kernel/renderer.c kernel/grapheme.c kernel/terminal_view.c -o build/tests/console
	build/tests/console

.PHONY: check-basics check-soak
check-basics: iso check-runtime-unit check-console-unit
	python3 scripts/check-basics.py
check-soak: iso
	python3 scripts/check-basics.py --soak-seconds 3600

.PHONY: check-diagnostics
check-diagnostics: iso check-monitor-unit check-table-unit
	python3 scripts/check-kernel.py --diagnostics

.PHONY: check-release
check-release: check-shell-unit check-settings-unit check-grapheme-unit check-renderer-unit check-completion-unit
check-release: check-terminal-prompt-unit
check-release: check-table-unit check-terminal-view-unit
check-release: iso build/user/fsio.elf build/user/hold.elf build/user/fsfault.elf check-keyboard-unit check-utf8-unit check-acpi check-memory-unit check-pmm-unit check-vmm-unit check-heap-unit check-processes-unit check-resources-unit check-scheduler-unit check-address-space-unit check-elf-unit check-monitor-unit check-runtime-unit check-console-unit check-block-unit check-ata-unit check-vfs-unit check-ramfs-unit check-bootfs-unit check-fat32-unit check-fat32-write-unit
	python3 scripts/check-release.py

# Compatibilidade com os comandos da etapa anterior: agora incluem o kernel.
.PHONY: bootloader-iso run-bootloader run-bootloader-uefi check-bootloader
bootloader-iso: iso
run-bootloader: run
run-bootloader-uefi: run-uefi
check-bootloader: check-kernel


build/kernel/hal_cpu.o: arch/x86_64/cpu.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/hal_cpu_info.o: arch/x86_64/cpu_info.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/hal_cpu_selftest.o: kernel/hal_cpu_selftest.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/hal_cpu.o build/kernel/hal_cpu_info.o: KERNEL_CFLAGS += -Iarch/x86_64/include

# Stage 2: explicit source locations; preserve existing artifact paths.
build/kernel/interrupts.o: arch/x86_64/interrupts.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

# Separate object name also leaves stale stage-6 process.d prerequisites unused.
build/kernel/process_runtime.o: kernel/process.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/context.o: arch/x86_64/context.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/context_core.o: arch/x86_64/context_core.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/process_selftest.o: arch/x86_64/process_selftest.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/vmm.o: arch/x86_64/mm/vmm.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/vmm_core.o: arch/x86_64/mm/vmm_core.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/address_space.o: arch/x86_64/mm/address_space.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/address_space_core.o: arch/x86_64/mm/address_space_core.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/panic.o: arch/x86_64/panic.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/serial.o: drivers/serial/uart16550.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/keyboard.o: drivers/keyboard/ps2.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/keyboard_runtime.o: kernel/keyboard.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/mmio.o: arch/x86_64/mmio.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/framebuffer.o: drivers/video/framebuffer.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/pci_core.o: platform/pc/pci_core.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/ata_core.o: drivers/storage/ata_pio.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/storage.o: drivers/storage/ata_runtime.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/power.o: platform/pc/power.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/acpi_s5.o: platform/pc/acpi_s5.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/cmos.o: drivers/rtc/cmos.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/hal_io.o: arch/x86_64/io.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/syscall_dispatch.o: arch/x86_64/syscall_dispatch.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/syscall_services.o: kernel/syscall_dispatch.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/executable.o: arch/x86_64/executable.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/boot_requests.o: boot/limine/requests.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/boot_convert.o: boot/limine/convert.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/platform_boot.o: platform/pc/boot.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/platform_acpi.o: platform/pc/acpi.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/boot_selftest.o: arch/x86_64/boot_selftest.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/platform_pci.o: platform/pc/pci.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

build/kernel/interrupts.o build/kernel/context.o build/kernel/context_core.o build/kernel/process_selftest.o build/kernel/vmm.o build/kernel/vmm_core.o build/kernel/address_space.o build/kernel/address_space_core.o build/kernel/panic.o build/kernel/hal_io.o build/kernel/syscall_dispatch.o build/kernel/boot_selftest.o: KERNEL_CFLAGS += -Iarch/x86_64/include


# Stage 4: CPU tables, controller and generic IRQ dispatch.
build/kernel/hal_interrupts.o: kernel/hal_interrupts.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/interrupt_state.o: arch/x86_64/interrupt_state.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/descriptors.o: arch/x86_64/descriptors.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/apic.o: arch/x86_64/apic.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/fault.o: arch/x86_64/fault.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/pic.o: platform/pc/pic.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/interrupt_state.o build/kernel/descriptors.o build/kernel/apic.o build/kernel/fault.o: KERNEL_CFLAGS += -Iarch/x86_64/include


# Stage 5: hardware sources and generic time/calendar accounting.
build/kernel/time_core.o: kernel/time_core.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/hal_timer.o: kernel/hal_timer.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/timer.o: kernel/timer.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/calendar.o: kernel/calendar.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/hal_time_selftest.o: kernel/hal_time_selftest.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/pit.o: drivers/timer/pit.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

-include $(wildcard build/kernel/*.d)
$(KERNEL_OBJECTS): build/include/messages.h

.PHONY: check-completion-unit
check-completion-unit: build/include/messages.h
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/completion_test.c kernel/completion.c -o build/tests/completion
	build/tests/completion

.PHONY: check-terminal-modern check-terminal-settings
check-terminal-modern: iso check-shell-unit check-completion-unit check-grapheme-unit
	python3 scripts/check-terminal-modern.py
check-terminal-settings: iso check-settings-unit check-renderer-unit
	python3 scripts/check-terminal-settings.py

.PHONY: check-terminal-prompt-unit
check-terminal-prompt-unit:
	python3 tests/terminal_prompt_test.py

.PHONY: check-source-layout
check-source-layout:
	python3 scripts/check-source-layout.py

.PHONY: check-hal-cpu-unit
check-hal-cpu-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -pthread -Ihal/include -Iarch/x86_64/include tests/hal_cpu_test.c arch/x86_64/cpu.c arch/x86_64/cpu_info.c -o build/tests/hal-cpu
	build/tests/hal-cpu
check-release: check-hal-cpu-unit

.PHONY: check-hal-interrupts-unit check-nmi
check-hal-interrupts-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iplatform/pc/include -Iarch/x86_64/include tests/hal_interrupts_test.c kernel/hal_interrupts.c arch/x86_64/fault.c platform/pc/pic.c -o build/tests/hal-interrupts
	build/tests/hal-interrupts
	build/tests/hal-interrupts --pic
check-nmi: iso
	python3 scripts/check-nmi.py
check-release: check-hal-interrupts-unit

.PHONY: check-hal-time-unit check-time
check-hal-time-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iplatform/pc/include tests/hal_time_test.c kernel/time_core.c kernel/hal_timer.c drivers/timer/pit.c -o build/tests/hal-time
	build/tests/hal-time
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include tests/calendar_test.c kernel/calendar.c kernel/fat32_clock.c drivers/rtc/cmos.c -o build/tests/calendar
	build/tests/calendar
check-time: iso check-hal-time-unit
	python3 scripts/check-time.py
check-release: check-hal-time-unit

.PHONY: check-hal-memory-unit
check-hal-memory-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iarch/x86_64/include tests/hal_memory_test.c arch/x86_64/mm/address_space_core.c kernel/hal_memory.c tests/host/memory_interrupts.c -o build/tests/hal-memory
	build/tests/hal-memory
check-release: check-hal-memory-unit

.PHONY: check-hal-context-unit
check-hal-context-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iarch/x86_64/include tests/context_test.c arch/x86_64/context_core.c kernel/hal_context.c -o build/tests/context
	build/tests/context

check-release: check-hal-context-unit

.PHONY: check-syscall-dispatch-unit
check-syscall-dispatch-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iarch/x86_64/include tests/syscall_dispatch_test.c kernel/syscall_dispatch.c arch/x86_64/syscall_dispatch.c -o build/tests/syscall-dispatch
	build/tests/syscall-dispatch

check-release: check-syscall-dispatch-unit

.PHONY: check-boot-info-unit check-platform-acpi-unit
check-boot-info-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include tests/boot_info_test.c boot/limine/convert.c kernel/boot_info.c kernel/memory.c -o build/tests/boot-info
	build/tests/boot-info

check-platform-acpi-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iplatform/pc/include tests/platform_acpi_test.c platform/pc/acpi.c platform/pc/acpi_s5.c -o build/tests/platform-acpi
	build/tests/platform-acpi

check-release: check-boot-info-unit check-platform-acpi-unit

.PHONY: check-device-unit check-mmio-unit check-pci-unit check-ps2-unit check-serial-unit
check-device-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include tests/device_test.c kernel/hal_device.c tests/host/memory_interrupts.c -o build/tests/device
	build/tests/device
check-mmio-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ihal/include tests/mmio_test.c arch/x86_64/mmio.c -o build/tests/mmio
	build/tests/mmio
check-pci-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iplatform/pc/include tests/pci_test.c platform/pc/pci_core.c platform/pc/pci.c tests/host/memory_interrupts.c tests/host/port_interrupts.c -o build/tests/pci
	build/tests/pci
check-ps2-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include tests/ps2_test.c drivers/keyboard/ps2.c -o build/tests/ps2
	build/tests/ps2
check-serial-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include tests/serial_test.c drivers/serial/uart16550.c kernel/hal_device.c tests/host/memory_interrupts.c tests/host/port_interrupts.c -o build/tests/serial
	build/tests/serial
check-release: check-device-unit check-mmio-unit check-pci-unit check-ps2-unit check-serial-unit

build/kernel/power_policy.o: kernel/power.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/machine_reset.o: arch/x86_64/reset.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
build/kernel/power_s5.o: platform/pc/power_s5.c toolchain.mk Makefile build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@

.PHONY: check-hal-power-unit check-power-machine-unit check-power-policy-unit
check-hal-power-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ihal/include tests/hal_power_test.c kernel/hal_power.c tests/host/memory_interrupts.c -o build/tests/hal-power
	build/tests/hal-power
	build/tests/hal-power --unsupported
check-power-machine-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iplatform/pc/include tests/power_machine_test.c platform/pc/power_s5.c arch/x86_64/reset.c -o build/tests/power-machine
	build/tests/power-machine
check-power-policy-unit: build/include/messages.h
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iplatform/pc/include -Ibuild/include tests/power_policy_test.c kernel/power.c kernel/hal_power.c tests/host/memory_interrupts.c -o build/tests/power-policy
	build/tests/power-policy
check-release: check-hal-power-unit check-power-machine-unit check-power-policy-unit

.PHONY: check-devices-unit check-devices
check-devices-unit: build/include/messages.h build/include/commands.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Ibuild/include tests/devices_test.c kernel/devices.c kernel/hal_device.c tests/host/memory_interrupts.c kernel/shell.c kernel/i18n.c kernel/table_format.c kernel/grapheme.c kernel/utf8.c -o build/tests/devices
	build/tests/devices
check-devices: iso check-devices-unit
	python3 scripts/check-devices.py
check-release: check-devices-unit

.PHONY: check-subsystems
check-subsystems: iso build/user/fsio.elf build/user/hold.elf build/user/fsfault.elf check-source-layout
check-subsystems: check-shell-unit check-completion-unit check-keyboard-unit check-utf8-unit check-grapheme-unit check-renderer-unit check-console-unit check-table-unit check-terminal-view-unit check-terminal-prompt-unit check-settings-unit check-devices-unit
check-subsystems: check-vfs-unit check-ramfs-unit check-bootfs-unit check-fat32-unit check-fat32-write-unit check-elf-unit check-address-space-unit
	python3 scripts/check-subsystems.py
check-shell-unit: tests/fixtures/commands-v0.5.txt
