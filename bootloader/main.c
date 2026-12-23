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

int main(void)
{
    uart_init();

    uart_puts("\nBootloader started\n");

    if (initialized_value == 1234 && zero_value == 0) {
        uart_puts("Memory initialized OK\n");
    } else {
        uart_puts("Memory initialization fail\n");
    }

    uart_puts("ARM cortex-m3 is running\n");

    volatile const uint32_t *vectors = (volatile const uint32_t *)APP_BASE;

    uint32_t app_sp = vectors[0];
    uint32_t app_reset = vectors[1];

    uint32_t reset_addr = app_reset & ~1U;

    // vector table validation
    uart_puts("Validating firmware...\n");

    const char *error = image_validate(
        APP_SLOT_BASE,
        APP_SLOT_SIZE
    );

    if (error == 0) {
        uart_puts("Firmware validation successful\n");
        uart_puts("Jumping to application...\n");

        jump_to_application(
            APP_SLOT_BASE + IMAGE_HEADER_SIZE
        );
    }

    uart_puts("Firmware rejected: ");
    uart_puts(error);
    uart_puts("\n");

    while (1) {
        __asm volatile ("wfi");
    }
}
