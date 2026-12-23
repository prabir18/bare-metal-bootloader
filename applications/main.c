#include <stdint.h>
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
    UART_CTRL = 3; 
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



int main(void) {
    uart_init();

#if APP_SLOT == 2
    uart_puts("\nApplication B started!\n");
    uart_puts("Firmware version 2 running\n");
    uart_puts("Press c to confirm firmware\n");
#else
    uart_puts("\nApplication A started!\n");
    uart_puts("Firmware version 1 running\n");
    uart_puts("Press u to request update\n");
#endif

    uart_puts("Press r to reset\n");

    if (initialized_value != 1234 ||
        zero_value != 0) {
        uart_puts("Memory initialization FAILED\n");
        system_reset();
    }

    uart_puts("Application memory initialized OK\n");

    while (1) {

        /* Wait for received character */
        if (!(UART_STATE & 2U)) {
            continue;
        }

        char command = (char)UART_DATA;

#if APP_SLOT == 1

        if (command == 'u') {
            uart_puts("Update requested\n");

            boot_state_write(BOOT_B_PENDING);

            system_reset();
        }

        if (command == 'i') {
            uart_puts("Firmware installation requested\n");

            boot_state_write(BOOT_B_INSTALL);

            system_reset();
        }

#else

        if (command == 'c' &&
            boot_state_read() == BOOT_B_TRIAL) {

            boot_state_write(BOOT_B_CONFIRMED);

            uart_puts("Firmware B confirmed!\n");
        }

#endif

        if (command == 'r') {
            uart_puts("Resetting device...\n");
            system_reset();
        }
    }
}
