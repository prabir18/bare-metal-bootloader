CC = arm-none-eabi-gcc

CFLAGS = -mcpu=cortex-m3 -mthumb -g3 -O0 -Wall -Wextra -ffreestanding -fno-builtin

LDFLAGS = -nostdlib -T linker/bootloader.ld -Wl,-Map=build/bootloader.map

SOURCES = bootloader/startup.s bootloader/main.c
TARGET = build/bootloader.elf

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(SOURCES) linker/bootloader.ld
	mkdir -p build
	$(CC) $(CFLAGS) $(LDFLAGS) $(SOURCES) -o $(TARGET)

run: $(TARGET)
	qemu-system-arm -M mps2-an385 -nographic -kernel $(TARGET)

clean:
	rm -rf build
