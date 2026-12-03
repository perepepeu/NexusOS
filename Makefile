include toolchain.mk
include mk/kernel.mk

KERNEL_OBJECTS := $(addprefix $(BUILD_DIR)/obj/,$(addsuffix .o,$(basename $(KERNEL_SOURCES) $(ARCH_SOURCES))))

MAKE_CONFIG := Makefile toolchain.mk mk/kernel.mk mk/toolchains/$(TOOLCHAIN).mk mk/arch/$(ARCH).mk
BUILD_CONFIG := $(BUILD_DIR)/config.stamp
USER_PROGRAMS := alpha beta fault busy fsio hold fsfault syscall-test read-test ipc-probe window-probe compositor-probe gui-controls gui-notes sysinfo appearance
PUBLIC_USER_ELFS := $(addprefix $(BUILD_ROOT)/user/,$(addsuffix .elf,$(USER_PROGRAMS)))
USER_OBJECTS := $(addprefix $(BUILD_DIR)/user/,elf_alpha.o elf_beta.o elf_fault.o elf_busy.o elf_fsio.o elf_fshold.o elf_fsfault.o syscall_test.o syscall_registers.o read_test.o elf_start.o ipc_probe.o window_probe.o wm_model.o wm_utf8.o wm_runtime.o compositor_probe.o comp_graphics2d.o comp_graphics_text.o comp_renderer.o comp_font.o comp_psf2.o comp_grapheme.o)

.DEFAULT_GOAL := iso
.DELETE_ON_ERROR:
OVMF ?= /usr/share/OVMF/OVMF_CODE_4M.fd
DISPLAY_BACKEND ?= gtk

build/include/ui_atlas.inc: scripts/build-ui-font.py assets/fonts/ui-atlas.json assets/fonts/DejaVuSans.ttf
	python3 scripts/build-ui-font.py
$(BUILD_DIR)/obj/gui/ui_style.o: build/include/ui_atlas.inc
$(BUILD_DIR)/user/ui_style.o: gui/ui_style.c build/include/ui_atlas.inc
	mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -Ibuild/include -c $< -o $@
.PHONY: check-settings-unit
.PHONY: check-ui-style-unit
check-ui-style-unit: build/include/ui_atlas.inc build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Igui/include -Ikernel/include -Ibuild/include tests/ui_style_test.c gui/ui_style.c kernel/graphics2d.c kernel/font.c kernel/psf2.c kernel/grapheme.c kernel/utf8.c -o build/tests/ui-style
	build/tests/ui-style
check-release: check-ui-style-unit
.PHONY: check-desktop-unit check-desktop run-desktop
check-desktop-unit: build/include/terminus_font.inc build/include/unicode.inc build/include/messages.h build/include/ui_atlas.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Igui/include -Ikernel/include -Ihal/include -Ibuild/include tests/desktop_test.c gui/desktop.c gui/ui_style.c gui/animation.c gui/window_manager.c kernel/graphics_resources.c kernel/graphics_text.c kernel/graphics2d.c kernel/renderer.c kernel/font.c kernel/psf2.c kernel/grapheme.c kernel/utf8.c kernel/i18n.c kernel/settings_core.c kernel/table_format.c -o build/tests/desktop
	build/tests/desktop
check-release: check-desktop-unit
check-desktop: iso check-desktop-unit
	python3 scripts/check-desktop.py
run-desktop: iso
	python3 scripts/check-desktop.py --prepare-only
	$(QEMU) $(QEMUFLAGS) -cdrom build/nexusos-desktop.iso -display $(DISPLAY_BACKEND) -serial mon:stdio
.PHONY: check-libgui-unit check-libgui run-libgui
check-libgui-unit: build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Igui/include -Ikernel/include -Ibuild/include tests/libgui_test.c gui/libgui.c kernel/graphics2d.c kernel/graphics_text.c kernel/renderer.c kernel/font.c kernel/psf2.c kernel/grapheme.c kernel/utf8.c -o build/tests/libgui
	build/tests/libgui
check-release: check-libgui-unit
check-libgui: iso check-libgui-unit
	python3 scripts/check-libgui.py
run-libgui: iso
	python3 scripts/check-libgui.py --prepare-only
	$(QEMU) $(QEMUFLAGS) -cdrom build/nexusos-libgui.iso -display $(DISPLAY_BACKEND) -serial mon:stdio
.PHONY: check-compositor-unit
check-compositor-unit: build/include/terminus_font.inc build/include/unicode.inc build/include/messages.h
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Igui/include -Ikernel/include -Ihal/include -Ibuild/include tests/compositor_test.c gui/animation.c gui/surfaces.c gui/compositor.c gui/window_manager.c gui/window_paint.c kernel/graphics_present.c kernel/graphics_cursor.c kernel/graphics_resources.c kernel/graphics_text.c kernel/graphics2d.c kernel/renderer.c kernel/font.c kernel/psf2.c kernel/grapheme.c kernel/utf8.c kernel/i18n.c -o build/tests/compositor
	build/tests/compositor
check-release: check-compositor-unit
.PHONY: check-compositor run-compositor
check-compositor: iso check-compositor-unit check-syscall-dispatch-unit
	python3 scripts/check-compositor.py
run-compositor: iso
	python3 scripts/check-compositor.py --prepare-only
	$(QEMU) $(QEMUFLAGS) -cdrom build/nexusos-compositor.iso -display $(DISPLAY_BACKEND) -serial mon:stdio
.PHONY: check-windows-unit
check-windows-unit: build/include/terminus_font.inc build/include/unicode.inc build/include/messages.h
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Igui/include -Ikernel/include -Ibuild/include tests/window_manager_test.c gui/window_manager.c gui/window_paint.c gui/window_ipc.c kernel/gui_ipc_core.c kernel/graphics_resources.c kernel/graphics_text.c kernel/graphics2d.c kernel/renderer.c kernel/font.c kernel/psf2.c kernel/grapheme.c kernel/utf8.c kernel/i18n.c -o build/tests/windows
	build/tests/windows
check-release: check-windows-unit
.PHONY: check-windows run-windows
check-windows: iso check-windows-unit check-gui-ipc-unit
	python3 scripts/check-windows.py
run-windows: iso
	python3 scripts/check-windows.py --prepare-only
	$(QEMU) $(QEMUFLAGS) -cdrom build/nexusos-windows.iso -display $(DISPLAY_BACKEND) -serial mon:stdio
.PHONY: check-gui-ipc-unit
check-gui-ipc-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Ikernel/include tests/gui_ipc_test.c kernel/gui_ipc_core.c -o build/tests/gui-ipc
	build/tests/gui-ipc
check-release: check-gui-ipc-unit
.PHONY: check-gui-ipc
check-gui-ipc: iso check-gui-ipc-unit check-process-event-unit check-syscall-dispatch-unit
	python3 scripts/check-gui-ipc.py
.PHONY: check-graphics-text-unit check-graphics-assets-unit check-graphics-resources-unit
.PHONY: check-graphics-assets-vfs-unit
check-graphics-assets-vfs-unit: build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fno-builtin -fsanitize=address,undefined -fno-sanitize-recover=all -Ikernel/include -Ihal/include -Ibuild/include tests/graphics_assets_vfs_test.c kernel/graphics_assets.c kernel/graphics_assets_vfs.c kernel/graphics2d.c kernel/font.c kernel/psf2.c kernel/utf8.c kernel/vfs_core.c kernel/ramfs.c -o build/tests/graphics-assets-vfs
	build/tests/graphics-assets-vfs
check-release: check-graphics-assets-vfs-unit
check-graphics-text-unit: build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Ikernel/include -Ibuild/include tests/graphics_text_test.c kernel/graphics_text.c kernel/graphics2d.c kernel/renderer.c kernel/font.c kernel/psf2.c kernel/grapheme.c kernel/utf8.c -o build/tests/graphics-text
	build/tests/graphics-text
check-graphics-assets-unit: build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Ikernel/include -Ibuild/include tests/graphics_assets_test.c kernel/graphics_assets.c kernel/graphics2d.c kernel/font.c kernel/psf2.c kernel/utf8.c -o build/tests/graphics-assets
	build/tests/graphics-assets
check-graphics-resources-unit: build/include/terminus_font.inc build/include/unicode.inc build/include/messages.h
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Ikernel/include -Ibuild/include tests/graphics_resources_test.c kernel/graphics_resources.c kernel/graphics_text.c kernel/graphics2d.c kernel/renderer.c kernel/font.c kernel/psf2.c kernel/grapheme.c kernel/utf8.c kernel/i18n.c -o build/tests/graphics-resources
	build/tests/graphics-resources
check-release: check-graphics-text-unit check-graphics-assets-unit check-graphics-resources-unit
.PHONY: check-graphics-resources
check-graphics-resources: iso check-graphics-text-unit check-graphics-assets-unit check-graphics-assets-vfs-unit check-graphics-resources-unit
	python3 scripts/check-graphics-resources.py
check-settings-unit: build/include/messages.h build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/settings_test.c kernel/settings_core.c kernel/table_format.c kernel/grapheme.c kernel/utf8.c -o build/tests/settings
	build/tests/settings

.PHONY: check-renderer-unit
.PHONY: check-graphics-present-unit check-process-event-unit
.PHONY: check-cursor-unit
check-cursor-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -Ikernel/include -Ihal/include tests/cursor_test.c kernel/graphics_cursor.c kernel/graphics_present.c kernel/graphics2d.c -o build/tests/cursor
	build/tests/cursor
check-release: check-cursor-unit
.PHONY: check-cursor run-cursor
check-cursor: iso check-cursor-unit
	python3 scripts/check-cursor.py
run-cursor: iso
	python3 scripts/check-cursor.py --prepare-only
	$(QEMU) $(QEMUFLAGS) -cdrom build/nexusos-cursor.iso -display $(DISPLAY_BACKEND) -serial mon:stdio
check-graphics-present-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -pthread -fsanitize=address,undefined -Ikernel/include -Ihal/include tests/graphics_present_test.c kernel/graphics_present.c kernel/graphics_cursor.c kernel/graphics2d.c -o build/tests/graphics-present
	build/tests/graphics-present
check-process-event-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -O2 -g -fsanitize=address,undefined -Ikernel/include -Ihal/include tests/process_event_test.c kernel/process_core.c -o build/tests/process-event
	build/tests/process-event
check-release: check-graphics-present-unit check-process-event-unit
.PHONY: check-graphics-present
check-graphics-present: iso check-graphics-present-unit check-process-event-unit
	python3 scripts/check-graphics-present.py

.PHONY: check-graphics2d-unit
check-graphics2d-unit: build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ibuild/include tests/graphics2d_test.c kernel/graphics2d.c kernel/graphics2d_text.c kernel/renderer.c kernel/psf2.c kernel/font.c kernel/grapheme.c kernel/utf8.c -o build/tests/graphics2d
	build/tests/graphics2d
check-release: check-graphics2d-unit

check-renderer-unit: build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/renderer_test.c kernel/renderer.c kernel/psf2.c kernel/font.c kernel/grapheme.c kernel/utf8.c -o build/tests/renderer
	build/tests/renderer

build/include/unicode.inc: unicode/17.0.0/*.txt scripts/gen-unicode.py
	python3 scripts/gen-unicode.py
$(BUILD_DIR)/obj/kernel/grapheme.o: build/include/unicode.inc
.PHONY: check-grapheme-unit
check-grapheme-unit: build/include/unicode.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/grapheme_test.c kernel/grapheme.c kernel/utf8.c -o build/tests/grapheme
	build/tests/grapheme

build/include/messages.h build/include/messages.inc build/include/commands.inc &: locales/en-US.json locales/pt-BR.json locales/commands.tsv locales/options.tsv scripts/gen-catalog.py
	python3 scripts/gen-catalog.py
$(BUILD_DIR)/obj/kernel/shell.o $(BUILD_DIR)/obj/kernel/i18n.o: build/include/messages.h build/include/messages.inc build/include/commands.inc
$(KERNEL_OBJECTS): build/include/messages.h

.PHONY: check-shell-unit
check-shell-unit: build/include/messages.h build/include/messages.inc build/include/commands.inc
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -Ikernel/include -Ihal/include -Iboot/limine/include -Iplatform/pc/include -Ibuild/include tests/shell_test.c kernel/shell.c kernel/i18n.c -o build/tests/shell
	build/tests/shell

build/include/terminus_font.inc: fonts/terminus/ter-u16n.bdf scripts/gen-font.py
	python3 scripts/gen-font.py $< $@
$(BUILD_DIR)/obj/kernel/font.o: build/include/terminus_font.inc

.PHONY: check-toolchain
check-toolchain:
	bash scripts/check-toolchain.sh "$(CC)" "$(AS)" "$(LD)" "$(ARCH)" "$(CFLAGS)" "$(ASFLAGS)" "$(LDFLAGS)"

.PHONY: setup-limine kernel iso run run-uefi check-kernel check-kernel-arch
setup-limine:
	bash scripts/setup-limine.sh

KERNEL_CFLAGS := $(CFLAGS) $(ARCH_KERNEL_CFLAGS) -fno-asynchronous-unwind-tables -fno-unwind-tables -O2 -Igui/include -Ikernel/include -Ihal/include -Iboot/limine/include -I$(PLATFORM_DIR)/include -Ibuild/include -I$(BUILD_DIR)/include -MMD -MP

kernel: check-source-layout $(BUILD_ROOT)/kernel.elf

check-kernel-arch:
	@test "$(ARCH)" = x86_64 || { echo "O kernel inicial suporta apenas ARCH=x86_64."; exit 1; }

build/include/version.h: VERSION Makefile
	mkdir -p $(@D)
	printf '#define NEXUS_VERSION "%s"\n' "$$(tr -d '\r\n' < VERSION)" > $@



$(BUILD_DIR)/include/syscall_abi.inc: kernel/include/syscall_abi.h scripts/gen-syscall-abi.py
	mkdir -p $(@D)
	python3 scripts/gen-syscall-abi.py $< $@

USER_CFLAGS := $(CFLAGS) -fno-asynchronous-unwind-tables -fno-unwind-tables -Os -MMD -MP -Iuser/include -I$(USER_ARCH_DIR)/include -Igui/include -Ikernel/include -Ihal/include -Iboot/limine/include -I$(PLATFORM_DIR)/include

$(BUILD_DIR)/user/%.o: user/%.c user/include/syscall.h user/include/syscall_transport.h $(USER_ARCH_DIR)/include/arch/syscall_transport.h kernel/include/syscall_abi.h Makefile
	mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -c $< -o $@

$(BUILD_DIR)/user/elf_start.o: $(USER_ARCH_DIR)/asm/elf_start.asm $(BUILD_DIR)/include/syscall_abi.inc Makefile
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) -I$(BUILD_DIR)/include/ $< -o $@

$(BUILD_DIR)/user/elf_alpha.o $(BUILD_DIR)/user/elf_beta.o $(BUILD_DIR)/user/elf_fault.o $(BUILD_DIR)/user/elf_busy.o: user/include/elf_runtime.h

$(BUILD_DIR)/user/alpha.elf: $(BUILD_DIR)/user/elf_alpha.o $(BUILD_DIR)/user/elf_start.o $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/elf_alpha.o -o $@

$(BUILD_DIR)/user/ipc-probe.elf: $(BUILD_DIR)/user/ipc_probe.o $(BUILD_DIR)/user/elf_start.o $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/ipc_probe.o -o $@

$(BUILD_DIR)/user/wm_model.o: gui/window_manager.c
	mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -c $< -o $@
$(BUILD_DIR)/user/wm_utf8.o: kernel/utf8.c
	mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -c $< -o $@
$(BUILD_DIR)/user/wm_runtime.o: kernel/runtime.c
	mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -c $< -o $@
$(BUILD_DIR)/user/window-probe.elf: $(BUILD_DIR)/user/window_probe.o $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/wm_model.o $(BUILD_DIR)/user/wm_utf8.o $(BUILD_DIR)/user/wm_runtime.o $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(filter %.o,$^) -o $@

$(BUILD_DIR)/user/comp_%.o: kernel/%.c build/include/terminus_font.inc build/include/unicode.inc
	mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -Ibuild/include -c $< -o $@
$(BUILD_DIR)/user/libgui.o: gui/libgui.c
	mkdir -p $(@D)
	$(CC) $(USER_CFLAGS) -c $< -o $@
LIBGUI_OBJECTS := $(BUILD_DIR)/user/libgui.o $(BUILD_DIR)/user/ui_style.o $(BUILD_DIR)/user/libgui_platform.o $(BUILD_DIR)/user/wm_utf8.o $(BUILD_DIR)/user/wm_runtime.o $(addprefix $(BUILD_DIR)/user/comp_,graphics2d.o graphics_text.o renderer.o font.o psf2.o grapheme.o)
USER_OBJECTS += $(BUILD_DIR)/user/libgui.o $(BUILD_DIR)/user/libgui_platform.o $(BUILD_DIR)/user/gui_controls.o $(BUILD_DIR)/user/gui_notes.o
USER_OBJECTS += $(BUILD_DIR)/user/sysinfo.o $(BUILD_DIR)/user/appearance.o $(BUILD_DIR)/user/ui_style.o
$(BUILD_DIR)/user/libgui.a: $(LIBGUI_OBJECTS)
	$(AR) rcs $@ $^
$(BUILD_DIR)/user/gui-controls.elf: $(BUILD_DIR)/user/gui_controls.o $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/libgui.a $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(filter %.o %.a,$^) -o $@
	python3 scripts/check-elf-arch.py $(ARCH) $@
$(BUILD_DIR)/user/gui-notes.elf: $(BUILD_DIR)/user/gui_notes.o $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/libgui.a $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(filter %.o %.a,$^) -o $@
	python3 scripts/check-elf-arch.py $(ARCH) $@
$(BUILD_DIR)/user/sysinfo.elf: $(BUILD_DIR)/user/sysinfo.o $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/libgui.a $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(filter %.o %.a,$^) -o $@
	python3 scripts/check-elf-arch.py $(ARCH) $@
$(BUILD_DIR)/user/appearance.elf: $(BUILD_DIR)/user/appearance.o $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/libgui.a $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(filter %.o %.a,$^) -o $@
	python3 scripts/check-elf-arch.py $(ARCH) $@
$(BUILD_DIR)/user/compositor-probe.elf: $(BUILD_DIR)/user/compositor_probe.o $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/wm_utf8.o $(BUILD_DIR)/user/wm_runtime.o $(addprefix $(BUILD_DIR)/user/comp_,graphics2d.o graphics_text.o renderer.o font.o psf2.o grapheme.o) $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(filter %.o,$^) -o $@

$(BUILD_DIR)/user/beta.elf: $(BUILD_DIR)/user/elf_beta.o $(BUILD_DIR)/user/elf_start.o $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/elf_beta.o -o $@

$(BUILD_DIR)/user/fault.elf: $(BUILD_DIR)/user/elf_fault.o $(BUILD_DIR)/user/elf_start.o $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/elf_fault.o -o $@

$(BUILD_DIR)/user/busy.elf: $(BUILD_DIR)/user/elf_busy.o $(BUILD_DIR)/user/elf_start.o $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/elf_busy.o -o $@

$(BUILD_DIR)/user/fsio.elf: $(BUILD_DIR)/user/elf_fsio.o $(BUILD_DIR)/user/elf_start.o $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/elf_fsio.o -o $@

$(BUILD_DIR)/user/hold.elf: $(BUILD_DIR)/user/elf_fshold.o $(BUILD_DIR)/user/elf_start.o $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/elf_fshold.o -o $@

$(BUILD_DIR)/user/fsfault.elf: $(BUILD_DIR)/user/elf_fsfault.o $(BUILD_DIR)/user/elf_start.o $(USER_ELF_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(USER_ELF_LINKER) $(BUILD_DIR)/user/elf_start.o $(BUILD_DIR)/user/elf_fsfault.o -o $@

$(BUILD_DIR)/user/syscall_registers.o: $(USER_ARCH_DIR)/asm/syscall_registers.asm $(BUILD_DIR)/include/syscall_abi.inc Makefile
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) -I$(BUILD_DIR)/include/ $< -o $@

$(BUILD_DIR)/user/syscall-test.elf: $(BUILD_DIR)/user/syscall_test.o $(BUILD_DIR)/user/syscall_registers.o $(USER_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -T $(USER_LINKER) $(BUILD_DIR)/user/syscall_test.o $(BUILD_DIR)/user/syscall_registers.o -o $@

$(BUILD_DIR)/user/syscall-test.bin: $(BUILD_DIR)/user/syscall-test.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD_DIR)/user/read-test.elf: $(BUILD_DIR)/user/read_test.o $(USER_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -T $(USER_LINKER) $(BUILD_DIR)/user/read_test.o -o $@

$(BUILD_DIR)/user/read-test.bin: $(BUILD_DIR)/user/read-test.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD_DIR)/kernel.elf: $(KERNEL_OBJECTS) $(KERNEL_LINKER) $(BUILD_CONFIG) $(MAKE_CONFIG) scripts/check-elf-arch.py | check-kernel-arch
	python3 scripts/check-elf-arch.py $(ARCH) $(filter %.o,$^)
	$(LD) $(LDFLAGS) -z max-page-size=0x1000 -T $(KERNEL_LINKER) $(KERNEL_OBJECTS) -o $@

iso: $(BUILD_ROOT)/nexusos.iso

$(BUILD_DIR)/nexusos.iso: kernel setup-limine $(PUBLIC_USER_ELFS) $(BUILD_DIR)/user/alpha.elf $(BUILD_DIR)/user/beta.elf $(BUILD_DIR)/user/fault.elf $(BUILD_DIR)/user/busy.elf
	bash scripts/build-iso.sh boot/limine.conf $@ $(BUILD_DIR)

run: iso
	$(QEMU) $(QEMUFLAGS) -cdrom $(BUILD_ROOT)/nexusos.iso -display $(DISPLAY_BACKEND) -serial mon:stdio

run-uefi: iso
	$(QEMU) $(QEMUFLAGS) -cdrom $(BUILD_ROOT)/nexusos.iso -display $(DISPLAY_BACKEND) -serial mon:stdio -drive if=pflash,format=raw,readonly=on,file=$(OVMF)

.PHONY: debug debug-uefi gdb check-gdb
debug: iso
	$(QEMU) $(QEMUFLAGS) -cdrom $(BUILD_ROOT)/nexusos.iso -display $(DISPLAY_BACKEND) -serial mon:stdio -S -gdb tcp:127.0.0.1:1234
debug-uefi: iso
	$(QEMU) $(QEMUFLAGS) -cdrom $(BUILD_ROOT)/nexusos.iso -display $(DISPLAY_BACKEND) -serial mon:stdio -drive if=pflash,format=raw,readonly=on,file=$(OVMF) -S -gdb tcp:127.0.0.1:1234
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
check-fs-syscalls: iso $(BUILD_ROOT)/user/fsio.elf
	python3 scripts/check-fs-syscalls.py

.PHONY: check-fs-integration
check-fs-integration: iso $(BUILD_ROOT)/user/fsio.elf $(BUILD_ROOT)/user/hold.elf $(BUILD_ROOT)/user/fsfault.elf check-vfs-unit check-elf-unit check-fat32-write-unit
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
check-release: iso $(BUILD_ROOT)/user/fsio.elf $(BUILD_ROOT)/user/hold.elf $(BUILD_ROOT)/user/fsfault.elf check-keyboard-unit check-utf8-unit check-acpi check-memory-unit check-pmm-unit check-vmm-unit check-heap-unit check-processes-unit check-resources-unit check-scheduler-unit check-address-space-unit check-elf-unit check-monitor-unit check-runtime-unit check-console-unit check-block-unit check-ata-unit check-vfs-unit check-ramfs-unit check-bootfs-unit check-fat32-unit check-fat32-write-unit
	python3 scripts/check-release.py

# Compatibilidade com os comandos da etapa anterior: agora incluem o kernel.
.PHONY: bootloader-iso run-bootloader run-bootloader-uefi check-bootloader
bootloader-iso: iso
run-bootloader: run
run-bootloader-uefi: run-uefi
check-bootloader: check-kernel


# Stage 2: explicit source locations; preserve existing artifact paths.

# Separate object name also leaves stale stage-6 process.d prerequisites unused.





















# Stage 4: CPU tables, controller and generic IRQ dispatch.

# Stage 5: hardware sources and generic time/calendar accounting.

-include $(KERNEL_OBJECTS:.o=.d)
-include $(wildcard $(BUILD_DIR)/user/*.d)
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
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include tests/ps2_test.c drivers/keyboard/ps2.c drivers/ps2/controller.c drivers/mouse/ps2.c -o build/tests/ps2
	build/tests/ps2
.PHONY: check-mouse-unit
check-mouse-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include tests/mouse_test.c kernel/mouse_core.c drivers/mouse/ps2_decode.c -o build/tests/mouse
	build/tests/mouse
check-release: check-mouse-unit
.PHONY: check-mouse
check-mouse: iso check-mouse-unit check-ps2-unit
	python3 scripts/check-mouse.py
check-serial-unit:
	mkdir -p build/tests
	gcc -std=c11 -Wall -Wextra -Werror -g -O2 -fsanitize=address,undefined -Ikernel/include -Ihal/include tests/serial_test.c drivers/serial/uart16550.c kernel/hal_device.c tests/host/memory_interrupts.c tests/host/port_interrupts.c -o build/tests/serial
	build/tests/serial
check-release: check-device-unit check-mmio-unit check-pci-unit check-ps2-unit check-serial-unit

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
check-subsystems: iso $(BUILD_ROOT)/user/fsio.elf $(BUILD_ROOT)/user/hold.elf $(BUILD_ROOT)/user/fsfault.elf check-source-layout
check-subsystems: check-shell-unit check-completion-unit check-keyboard-unit check-utf8-unit check-grapheme-unit check-renderer-unit check-console-unit check-table-unit check-terminal-view-unit check-terminal-prompt-unit check-settings-unit check-devices-unit
check-subsystems: check-vfs-unit check-ramfs-unit check-bootfs-unit check-fat32-unit check-fat32-write-unit check-elf-unit check-address-space-unit
	python3 scripts/check-subsystems.py
check-shell-unit: tests/fixtures/commands-v0.5.txt

.PHONY: FORCE
FORCE:
CONFIG_KERNEL_CFLAGS := $(KERNEL_CFLAGS)
$(BUILD_CONFIG): FORCE
	mkdir -p $(@D)
	printf '%s\n' 'ARCH=$(ARCH)' 'CC=$(CC)' 'AS=$(AS)' 'LD=$(LD)' 'OBJCOPY=$(OBJCOPY)' 'CFLAGS=$(CONFIG_KERNEL_CFLAGS)' 'USER_CFLAGS=$(USER_CFLAGS)' 'ASFLAGS=$(ASFLAGS)' 'LDFLAGS=$(LDFLAGS)' > $@.tmp
	cmp -s $@.tmp $@ && rm -f $@.tmp || mv $@.tmp $@

$(KERNEL_OBJECTS) $(USER_OBJECTS): $(BUILD_CONFIG) $(MAKE_CONFIG)
$(filter $(BUILD_DIR)/obj/arch/%,$(KERNEL_OBJECTS)): KERNEL_CFLAGS += -I$(ARCH_DIR)/include
$(BUILD_DIR)/obj/%.o: %.c $(MAKE_CONFIG) build/include/version.h | check-kernel-arch
	mkdir -p $(@D)
	$(CC) $(KERNEL_CFLAGS) -c $< -o $@
$(BUILD_DIR)/obj/%.o: %.asm $(MAKE_CONFIG) $(BUILD_DIR)/include/syscall_abi.inc | check-kernel-arch
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) -I$(BUILD_DIR)/include/ $< -o $@

$(BUILD_DIR)/obj/arch/$(ARCH)/asm/user_mode.o: arch/$(ARCH)/asm/user_mode.asm $(BUILD_DIR)/user/syscall-test.bin $(BUILD_DIR)/user/read-test.bin
	mkdir -p $(@D)
	$(AS) $(ASFLAGS) -I$(BUILD_DIR)/include/ -DSYSCALL_TEST_IMAGE='"$(BUILD_DIR)/user/syscall-test.bin"' -DREAD_TEST_IMAGE='"$(BUILD_DIR)/user/read-test.bin"' $< -o $@

$(BUILD_ROOT)/kernel.elf: $(BUILD_DIR)/kernel.elf FORCE
	python3 scripts/check-elf-arch.py $(ARCH) $<
	mkdir -p $(@D)
	cmp -s $< $@ || cp $< $@
$(BUILD_ROOT)/user/%.elf: $(BUILD_DIR)/user/%.elf FORCE
	python3 scripts/check-elf-arch.py $(ARCH) $<
	mkdir -p $(@D)
	cmp -s $< $@ || cp $< $@
$(BUILD_ROOT)/user/%.bin: $(BUILD_DIR)/user/%.bin FORCE
	mkdir -p $(@D)
	cmp -s $< $@ || cp $< $@
$(BUILD_ROOT)/nexusos.iso: $(BUILD_DIR)/nexusos.iso FORCE
	mkdir -p $(@D)
	cmp -s $< $@ || cp $< $@

.PHONY: print-build-config
print-build-config:
	@printf '%s\n' 'ARCH=$(ARCH)' 'BUILD_DIR=$(BUILD_DIR)' 'CC=$(CC)' 'AS=$(AS)' 'LD=$(LD)' 'CFLAGS=$(CFLAGS)' 'KERNEL_LINKER=$(KERNEL_LINKER)' 'USER_LINKER=$(USER_LINKER)' 'SOURCES=$(KERNEL_SOURCES) $(ARCH_SOURCES)' 'OBJECTS=$(KERNEL_OBJECTS)'

.PHONY: check-build-unit
check-build-unit: build/include/messages.h build/include/commands.inc build/include/unicode.inc build/include/terminus_font.inc
	python3 tests/build_test.py
check-release: check-build-unit

.PHONY: check-privileged check-privileged-unit
check-privileged: kernel
	python3 scripts/check-privileged.py
check-privileged-unit:
	python3 tests/privileged_test.py
check-release: check-privileged check-privileged-unit
