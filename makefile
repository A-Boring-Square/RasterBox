CC := clang
LD := ld
NASM := nasm
QEMU := /usr/bin/qemu-system-x86_64

# Directories & Outputs
BUILD := build
IMG := $(BUILD)/rasterbox.img
KERNEL := $(BUILD)/kernel.bin
STAGE1 := $(BUILD)/stage1.bin
STAGE2 := $(BUILD)/stage2.bin

CFLAGS := \
--target=x86_64-none-elf -std=c11 -O2 -ffreestanding \
-fno-stack-protector -fno-pic -fno-pie -fno-builtin \
-mcmodel=kernel -mno-red-zone -mno-mmx -mno-sse -mno-sse2 \
-Wall -Wextra -Ikernel

LDFLAGS := \
-m elf_x86_64 \
-T kernel/linker.ld \
-nostdlib \
--oformat=binary \
-z max-page-size=0x1000

# Automatically discover all kernel C and ASM sources
K_CSRC := $(wildcard kernel/*.c)
K_ASRC := $(wildcard kernel/*.asm)
K_OBJS := \
$(patsubst kernel/%.c,$(BUILD)/kernel_%.o,$(K_CSRC)) \
$(patsubst kernel/%.asm,$(BUILD)/kernel_%.o,$(K_ASRC))

.PHONY: all clean run debug usb

all: $(IMG)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/kernel_%.o: kernel/%.asm | $(BUILD)
	$(NASM) -f elf64 $< -o $@

$(BUILD)/kernel_%.o: kernel/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(KERNEL): $(K_OBJS) kernel/linker.ld
	$(LD) $(LDFLAGS) $(K_OBJS) -o $@

$(STAGE1): boot/stage1.asm | $(BUILD)
	$(NASM) -f bin $< -o $@

$(STAGE2): boot/stage2.asm $(KERNEL) | $(BUILD)
	$(eval SECTORS := $(shell python3 -c "import os, math; print(max(1, math.ceil(os.path.getsize('$(KERNEL)') / 512)))"))
	@echo "[RasterBox] Kernel size: $$(wc -c < $(KERNEL)) bytes ($(SECTORS) sectors)"
	$(NASM) -f bin -DKERNEL_SECTORS=$(SECTORS) $< -o $@

$(IMG): $(STAGE1) $(STAGE2) $(KERNEL)
	cat $(STAGE1) $(STAGE2) $(KERNEL) > $@
	truncate -s 64M $@
	@echo "[RasterBox] Built bootable image: $@"

run: $(IMG)
	env -i DISPLAY="$$DISPLAY" WAYLAND_DISPLAY="$$WAYLAND_DISPLAY" XDG_RUNTIME_DIR="$$XDG_RUNTIME_DIR" HOME="$$HOME" PATH=/usr/local/bin:/usr/bin:/bin \
	$(QEMU) -drive format=raw,file=$(IMG),if=ide -m 256M -vga std

debug: $(IMG)
	env -i DISPLAY="$$DISPLAY" WAYLAND_DISPLAY="$$WAYLAND_DISPLAY" XDG_RUNTIME_DIR="$$XDG_RUNTIME_DIR" HOME="$$HOME" PATH=/usr/local/bin:/usr/bin:/bin \
	$(QEMU) -drive format=raw,file=$(IMG),if=ide -m 256M -vga std -s -S

usb: $(IMG)
ifndef DEV
	$(error Specify target block device, e.g.: make usb DEV=/dev/sdX)
endif
	@echo "WARNING: This will overwrite $(DEV). Press Ctrl+C within 5 seconds to abort..."
	@sleep 5
	sudo dd if=$(IMG) of=$(DEV) bs=4M status=progress conv=fsync

clean:
	rm -rf $(BUILD)
