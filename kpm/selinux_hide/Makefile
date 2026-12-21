KP_DIR ?= $(HOME)/realmeNeo2/ext/KernelPatch
TOOLCHAIN_DIR ?= $(HOME)/realmeNeo2/toolchain/clang-10

CC := $(TOOLCHAIN_DIR)/bin/clang
LD := $(TOOLCHAIN_DIR)/bin/ld.lld

INCLUDE_FLAGS := \
	-I$(KP_DIR)/kernel/. \
	-I$(KP_DIR)/kernel/include \
	-I$(KP_DIR)/kernel/patch/include \
	-I$(KP_DIR)/kernel/linux/include \
	-I$(KP_DIR)/kernel/linux/arch/arm64/include \
	-I$(KP_DIR)/kernel/linux/tools/arch/arm64/include

CFLAGS := \
	--target=aarch64-linux-gnu \
	-O2 -Wall -Wextra -Wno-unused-parameter \
	-fno-stack-protector -fno-pic -fno-pie -fno-common -fno-builtin \
	-fvisibility=hidden -mgeneral-regs-only \
	$(INCLUDE_FLAGS)

OBJS := selinux_hide_main.o

all: selinux_hide.kpm

%.o: %.c selinux_hide_uapi.h
	$(CC) $(CFLAGS) -c -o $@ $<

selinux_hide.kpm: $(OBJS)
	$(LD) -r -o $@ $(OBJS)

clean:
	rm -f $(OBJS) selinux_hide.kpm

.PHONY: all clean
