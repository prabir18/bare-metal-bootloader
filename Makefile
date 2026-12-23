CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy

CFLAGS = -mcpu=cortex-m3 -mthumb \
         -g3 -O0 -Wall -Wextra \
         -ffreestanding -fno-builtin

LDFLAGS = -nostdlib

BOOT = build/bootloader.elf

APP_A = build/application_a.elf
APP_B = build/application_b.elf

BIN_A = build/application_a.bin
BIN_B = build/application_b.bin

IMG_A = build/application_a.img
IMG_B = build/application_b.img

IMAGE_A ?= $(IMG_A)
IMAGE_B ?= $(IMG_B)

BOOT_SRC = bootloader/startup.s \
           bootloader/main.c \
           bootloader/jump.s \
           bootloader/image.c

APP_SRC = bootloader/startup.s \
          applications/main.c

.PHONY: all run debug clean test

all: $(BOOT) $(IMG_A) $(IMG_B)

$(BOOT): $(BOOT_SRC) bootloader/image.h linker/bootloader.ld common/boot_state.h
	mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) -T linker/bootloader.ld $(BOOT_SRC) -o $@

$(APP_A): $(APP_SRC) linker/application.ld common/boot_state.h
	mkdir -p build
	$(CC) $(CFLAGS) -DAPP_SLOT=1 $(LDFLAGS) -T linker/application.ld $(APP_SRC) -o $@

$(APP_B): $(APP_SRC) linker/application_b.ld common/boot_state.h
	mkdir -p build
	$(CC) $(CFLAGS) -DAPP_SLOT=2 $(LDFLAGS) -T linker/application_b.ld $(APP_SRC) -o $@

build/%.bin: build/%.elf
	$(OBJCOPY) -O binary $< $@

$(IMG_A): $(BIN_A) tools/package_image.py
	python3 tools/package_image.py $< $@ --version 1

$(IMG_B): $(BIN_B) tools/package_image.py
	python3 tools/package_image.py $< $@ --version 2

run: all
	qemu-system-arm -M mps2-an385 -nographic \
	-kernel $(BOOT) \
	-device loader,file=$(IMAGE_A),addr=0x10000,force-raw=on \
	-device loader,file=$(IMAGE_B),addr=0x90000,force-raw=on

debug: all
	qemu-system-arm -M mps2-an385 -nographic \
	-kernel $(BOOT) \
	-device loader,file=$(IMAGE_A),addr=0x10000,force-raw=on \
	-device loader,file=$(IMAGE_B),addr=0x90000,force-raw=on \
	-S -s

clean:
	rm -rf build

test: all
	python3 tools/test_boot.py