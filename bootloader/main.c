#include <stdint.h>
#include "image.h"

#define UART0_BASE 0x40004000UL

#define UART_DATA (*(volatile uint32_t *)(UART0_BASE + 0x00))

#define UART_STATE (*(volatile uint32_t *)(UART0_BASE + 0x04))

#define UART_CTRL (*(volatile uint32_t *)(UART0_BASE + 0x08))

#define UART_BAUDDIV (*(volatile uint32_t *)(UART0_BASE + 0x10))

// test .data and .bss initialization
volatile uint32_t initialized_value = 1234;
volatile uint32_t zero_value;

static void uart_init(void)
{
    UART_BAUDDIV = 16;
    UART_CTRL = 1; // enable transmitter 
}

static void uart_putc(char c)
{
    // wait until transmit FIFO isn't full
    while (UART_STATE & 1U) {
    }

    UART_DATA = (uint32_t)(uint8_t)c;
}

static void uart_puts(const char *str)
{
    while (*str) {
        if (*str == '\n') {
            uart_putc('\r');
        }

        uart_putc(*str++);
    }
}

extern void jump_to_application(uint32_t address)
    __attribute__((noreturn));

static void try_boot_slot(uint32_t base, const char *name) {
    uart_puts("Checking Slot ");
    uart_puts(name);
    uart_puts("...\n");

    const char *error =
        image_validate(base, APP_SLOT_SIZE);

    if (error != 0) {
        uart_puts("Firmware rejected: ");
        uart_puts(error);
        uart_puts("\n");
        return;
    }

    uart_puts("Firmware validation successful\n");
    uart_puts("Booting Slot ");
    uart_puts(name);
    uart_puts("\n");

    jump_to_application(base + IMAGE_HEADER_SIZE);
}


int main(void) {
    uart_init();

    uart_puts("\nBootloader started\n");

    if (initialized_value == 1234 &&
        zero_value == 0) {
        uart_puts("Memory initialized OK\n");
    }

    /* Try primary firmware */
    try_boot_slot(SLOT_A_BASE, "A");

    /* Only reached if Slot A is invalid */
    uart_puts("Attempting fallback...\n");

    try_boot_slot(SLOT_B_BASE, "B");

    /* Neither slot could be booted */
    uart_puts("No valid firmware available!\n");

    while (1) {
        __asm volatile ("wfi");
    }
}
