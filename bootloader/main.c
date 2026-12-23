#include <stdint.h>
#include "image.h"
#include "../common/boot_state.h"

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

    uint32_t state = boot_state_read();

    switch (state) {

    case BOOT_B_PENDING:
        uart_puts("Starting trial boot of B\n");

        boot_state_write(BOOT_B_TRIAL);

        try_boot_slot(SLOT_B_BASE, "B");

        uart_puts("Update rejected\n");
        boot_state_write(BOOT_B_REJECTED);

        try_boot_slot(SLOT_A_BASE, "A");
        break;

    case BOOT_B_TRIAL:
        uart_puts("Unconfirmed boot detected\n");
        uart_puts("Rolling back to Slot A\n");

        boot_state_write(BOOT_B_REJECTED);

        try_boot_slot(SLOT_A_BASE, "A");
        break;

    case BOOT_B_CONFIRMED:
        uart_puts("Slot B is confirmed\n");

        try_boot_slot(SLOT_B_BASE, "B");

        boot_state_write(BOOT_B_REJECTED);

        try_boot_slot(SLOT_A_BASE, "A");
        break;

    case BOOT_B_REJECTED:
        uart_puts("Previously rejected update\n");

        try_boot_slot(SLOT_A_BASE, "A");
        break;

    case BOOT_A_CONFIRMED:
    default:
        boot_state_write(BOOT_A_CONFIRMED);

        try_boot_slot(SLOT_A_BASE, "A");

        uart_puts("Attempting fallback...\n");

        boot_state_write(BOOT_B_TRIAL);

        try_boot_slot(SLOT_B_BASE, "B");

        boot_state_write(BOOT_B_REJECTED);
        break;
    }

    uart_puts("No valid firmware available!\n");

    while (1) {
        __asm volatile ("wfi");
    }
}
