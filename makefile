
CC = x86_64-elf-gcc
AS = nasm
GAS = x86_64-elf-as
LD = x86_64-elf-ld

CFLAGS = -std=gnu99 -ffreestanding -O2 -Wall -Wextra \
         -fno-stack-protector -mno-red-zone -mno-mmx -mno-sse -mno-sse2 \
         -mcmodel=kernel -fno-pic -no-pie -I inc

ASFLAGS = -f elf64
GASFLAGS = --64
LDFLAGS = -n -T core/linker.ld --allow-multiple-definition -Map=$(BUILD_DIR)/kernel.map

BUILD_DIR = build
OBJ_DIR = $(BUILD_DIR)/obj
BIN_DIR = $(BUILD_DIR)/bin

C_SOURCES = $(shell find boot core cpu drv gen mem fs -name "*.c" 2>/dev/null || true)
ASM_SOURCES = $(shell find boot core cpu drv gen mem fs -name "*.asm" 2>/dev/null || true)
GAS_SOURCES = $(shell find boot core cpu drv gen mem fs -name "*.S" 2>/dev/null || true)

C_OBJECTS = $(patsubst %.c, $(OBJ_DIR)/%.o, $(C_SOURCES))
ASM_OBJECTS = $(patsubst %.asm, $(OBJ_DIR)/%.o, $(ASM_SOURCES))
GAS_OBJECTS = $(patsubst %.S, $(OBJ_DIR)/%.o, $(GAS_SOURCES))

OBJECTS = $(C_OBJECTS) $(ASM_OBJECTS) $(GAS_OBJECTS)

KERNEL = $(BIN_DIR)/azurix.elf
ISO = azurix.iso
INITRD = initrd.cpio

.PHONY: all clean run debug

all: $(ISO)

$(ISO): $(KERNEL) iso/boot/grub/grub.cfg
	@echo "Creating ISO image: $@"
	@mkdir -p $(BUILD_DIR)/iso/boot/grub
	@cp $(KERNEL) $(BUILD_DIR)/iso/boot/azurix.elf
	@cp $(INITRD) $(BUILD_DIR)/iso/boot/initrd.cpio
	@cp -r iso/boot/grub $(BUILD_DIR)/iso/boot/
	@grub-mkrescue -o $@ $(BUILD_DIR)/iso
	@echo "ISO image is ready: $@"

$(KERNEL): $(OBJECTS)
	@echo "[LD] Linking kernel..."
	@mkdir -p $(dir $@)
	@$(LD) $(LDFLAGS) -o $@ $^
	@echo "Kernel is ready: $@"

$(OBJ_DIR)/%.o: %.asm
	@echo "[AS] $<"
	@mkdir -p $(dir $@)
	@$(AS) $(ASFLAGS) $< -o $@

$(OBJ_DIR)/%.o: %.S
	@echo "[GAS] $<"
	@mkdir -p $(dir $@)
	@$(GAS) $(GASFLAGS) $< -o $@

$(OBJ_DIR)/%.o: %.c
	@echo "[CC] $<"
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -c $< -o $@

run: $(ISO)
	@echo "[QEMU] Running azurix..."
	@qemu-system-x86_64 -cdrom $(ISO) -m 256M -cpu max -debugcon stdio -global isa-debugcon.iobase=0xe9

debug: $(ISO)
	@echo "[QEMU] Running azurix in debug mode..."
	@qemu-system-x86_64 -cdrom $(ISO) -m 256M -vga std -s -S &
	@gdb $(KERNEL) -ex 'target remote :1234'

clean:
	@echo "[CLEAN] Cleaning..."
	@rm -rf $(BUILD_DIR)
	@rm -f $(ISO)

rebuild: clean all

show-sources:
	@echo "C sources:"
	@echo $(C_SOURCES) | tr ' ' '\n' | sort
	@echo ""
	@echo "ASM sources:"
	@echo $(ASM_SOURCES) | tr ' ' '\n' | sort
	@echo ""
	@echo "GAS sources:"
	@echo $(GAS_SOURCES) | tr ' ' '\n' | sort
	@echo ""
	@echo "Object files:"
	@echo $(OBJECTS) | tr ' ' '\n' | sort