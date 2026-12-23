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

static uint8_t receive_update_byte(void)
{
    while (!(UART_STATE & 2U)) {
    }

    uint8_t data = (uint8_t)UART_DATA;

    // ack received byte
    uart_putc(0x06);

    return data;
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


static int install_slot_b(void)
{
    volatile uint8_t *slot =
        (volatile uint8_t *)SLOT_B_BASE;

    // mark the update as unbootable during transfer
    boot_state_write(BOOT_B_REJECTED);

    // invalidate existing firmware header
    *(volatile uint32_t *)SLOT_B_BASE = 0;

    uart_puts("UPDATE READY\n");

    // receive 4 byte image length
    uint32_t length = 0;

    for (uint32_t i = 0; i < 4; i++) {
        length |= (uint32_t)receive_update_byte()
                  << (8U * i);
    }

    if (length < IMAGE_HEADER_SIZE + 64U ||
        length > APP_SLOT_SIZE) {

        uart_puts("Invalid transfer length\n");
        return 0;
    }

    uint32_t magic = 0;

    // receive firmware image
    for (uint32_t i = 0; i < length; i++) {

        uint8_t data = receive_update_byte();

        // hold back magic until transfer completes
        if (i < 4) {
            magic |= (uint32_t)data << (8U * i);
        } else {
            slot[i] = data;
        }
    }

    const volatile image_header_t *header = (const volatile image_header_t *)SLOT_B_BASE;

    if (magic != IMAGE_MAGIC ||
        header->image_size != length - IMAGE_HEADER_SIZE) {

        uart_puts("Invalid received header\n");
        return 0;
    }

    // complete the header
    *(volatile uint32_t *)SLOT_B_BASE = magic;

    const char *error =
        image_validate(SLOT_B_BASE, APP_SLOT_SIZE);

    if (error != 0) {
        *(volatile uint32_t *)SLOT_B_BASE = 0;

        uart_puts("Received firmware rejected: ");
        uart_puts(error);
        uart_puts("\n");

        return 0;
    }

    uart_puts("UPDATE COMPLETE\n");

    return 1;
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

    case BOOT_B_INSTALL:
        uart_puts("Receiving new firmware\n");

        if (install_slot_b()) {
            boot_state_write(BOOT_B_PENDING);
            system_reset();
        }

        uart_puts("UPDATE REJECTED\n");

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
