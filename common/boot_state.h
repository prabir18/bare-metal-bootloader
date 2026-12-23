#ifndef BOOT_STATE_H
#define BOOT_STATE_H

#include <stdint.h>

#define BOOT_STATE_ADDR 0x00110000UL

#define BOOT_A_CONFIRMED 0xB0070001UL
#define BOOT_B_PENDING   0xB0070002UL
#define BOOT_B_TRIAL     0xB0070003UL
#define BOOT_B_CONFIRMED 0xB0070004UL
#define BOOT_B_REJECTED  0xB0070005UL

#define BOOT_B_INSTALL 0xB0070006UL

static inline uint32_t boot_state_read(void)
{
    return *(volatile uint32_t *)BOOT_STATE_ADDR;
}

static inline void boot_state_write(uint32_t state)
{
    *(volatile uint32_t *)BOOT_STATE_ADDR = state;
    __asm volatile ("dsb" ::: "memory");
}

static inline __attribute__((noreturn))
void system_reset(void)
{
    __asm volatile ("dsb" ::: "memory");

    *(volatile uint32_t *)0xE000ED0C =
        0x05FA0004UL;

    __asm volatile ("dsb" ::: "memory");

    while (1) {
    }
}

#endif
