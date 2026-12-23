#include <stdint.h>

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


int main(void) {
    uart_init();

#if APP_SLOT == 2
    uart_puts("\nApplication B started!\n");
    uart_puts("Firmware version 2 running\n");
#else
    uart_puts("\nApplication A started!\n");
    uart_puts("Firmware version 1 running\n");
#endif

    uart_puts("Bootloader handoff successful.\n");

    if (initialized_value == 1234 &&
        zero_value == 0) {
        uart_puts("Application memory initialized OK\n");
    }

    while (1) {
        __asm volatile ("wfi");
    }
}

