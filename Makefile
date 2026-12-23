CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy

CFLAGS = -mcpu=cortex-m3 -mthumb \
         -g3 -O0 -Wall -Wextra \
         -ffreestanding -fno-builtin

LDFLAGS = -nostdlib

BOOT = build/bootloader.elf
APP = build/application.elf
APP_BIN = build/application.bin

BOOT_SRC = bootloader/startup.s \
           bootloader/main.c \
           bootloader/jump.s

APP_SRC = bootloader/startup.s \
          applications/main.c

.PHONY: all run debug clean

all: $(BOOT) $(APP_BIN)

$(BOOT): $(BOOT_SRC) linker/bootloader.ld
	mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -T linker/bootloader.ld $(BOOT_SRC) -o $@

$(APP): $(APP_SRC) linker/application.ld
	mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -T linker/application.ld $(APP_SRC) -o $@

$(APP_BIN): $(APP)
	$(OBJCOPY) -O binary $< $@

run: all
	qemu-system-arm -M mps2-an385 -nographic \
	-kernel $(BOOT) \
	-device loader,file=$(APP_BIN),addr=0x10000,force-raw=on

debug: all
	qemu-system-arm -M mps2-an385 -nographic \
	-kernel $(BOOT) \
	-device loader,file=$(APP_BIN),addr=0x10000,force-raw=on \
	-S -s

clean:
	rm -rf build
