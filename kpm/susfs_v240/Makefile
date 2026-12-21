KP_DIR ?= $(HOME)/realmeNeo2/ext/KernelPatch
TOOLCHAIN_DIR ?= $(HOME)/realmeNeo2/toolchain/clang-10

CC := $(TOOLCHAIN_DIR)/bin/clang
LD := $(TOOLCHAIN_DIR)/bin/ld.lld

INCLUDE_DIRS := . include patch/include linux/include linux/arch/arm64/include linux/tools/arch/arm64/include
INCLUDE_FLAGS := $(foreach dir,$(INCLUDE_DIRS),-I$(KP_DIR)/kernel/$(dir))

CFLAGS := --target=aarch64-linux-gnu -O2 -Wall -Wextra -Wno-unused-parameter \
          -fno-stack-protector -fno-pic -fno-pie -fno-common -fno-builtin \
          -fvisibility=hidden -mgeneral-regs-only $(INCLUDE_FLAGS)

SRCS := susfs_main.c \
        feat_uname_cmdline.c \
        feat_priority_uid.c \
        feat_avc_spoof.c \
        feat_sus_path.c \
        feat_sus_map.c \
        feat_sus_kstat.c \
        feat_sus_mount.c

OBJS := $(SRCS:.c=.o)
TARGET := susfs_v240.kpm

all: $(TARGET)

$(TARGET): $(OBJS)
	$(LD) -r -o $@ $^

%.o: %.c susfs_core.h susfs_uapi.h stock_offsets_419.h
	$(CC) $(CFLAGS) -c -o $@ $<

.PHONY: clean
clean:
	rm -f $(OBJS) $(TARGET)
