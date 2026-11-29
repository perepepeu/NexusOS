# Common freestanding policy; supported implementations are explicitly selected.
ARCH ?= x86_64
TOOLCHAIN ?= gcc
ifneq ($(TOOLCHAIN),gcc)
$(error Toolchain nao implementada: $(TOOLCHAIN). Suportada: gcc)
endif
ifneq ($(ARCH),x86_64)
ifeq ($(ARCH),i686)
ifneq ($(strip $(MAKECMDGOALS)),check-toolchain)
$(error Kernel nao implementado para ARCH=i686. Apenas make check-toolchain ARCH=i686 e permitido)
endif
else
$(error Arquitetura nao implementada: $(ARCH). Kernel suportado: x86_64)
endif
endif
include mk/toolchains/$(TOOLCHAIN).mk
include mk/arch/$(ARCH).mk
CFLAGS := -std=c11 -ffreestanding -fno-stack-protector -fno-pie -fno-pic -Wall -Wextra -Werror -g $(ARCH_CFLAGS)
ASFLAGS := $(ARCH_ASFLAGS)
LDFLAGS := -nostdlib $(ARCH_LDFLAGS)
BUILD_ROOT ?= build
BUILD_DIR := $(BUILD_ROOT)/$(ARCH)
ARCH_DIR := arch/$(ARCH)
USER_ARCH_DIR := user/arch/$(ARCH)

ifneq ($(BUILD_ROOT),build)
ifneq ($(filter check-%,$(MAKECMDGOALS)),)
$(error Os testes check-* usam BUILD_ROOT=build. O diretorio alternativo aceita kernel, iso e run)
endif
endif
