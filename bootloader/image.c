#include "image.h"
#include <stddef.h>

_Static_assert(sizeof(image_header_t) == 16, "Invalid header layout");

static uint32_t crc32_update(
    uint32_t crc,
    const volatile uint8_t *data,
    uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        crc ^= data[i];

        for (uint32_t bit = 0; bit < 8; bit++) {
            if (crc & 1U) {
                crc = (crc >> 1) ^ 0xEDB88320U;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc;
}

const char *image_validate(uint32_t slot_base, uint32_t slot_size)
{
    const volatile image_header_t *header =
        (const volatile image_header_t *)slot_base;

    if (slot_size <= IMAGE_HEADER_SIZE) {
        return "Invalid slot size";
    }

    if (header->magic != IMAGE_MAGIC) {
        return "Invalid magic number";
    }

    if (header->version == 0) {
        return "Invalid firmware version";
    }

    uint32_t size = header->image_size;

    if (size < 64 ||
        size > slot_size - IMAGE_HEADER_SIZE) {
        return "Invalid image size";
    }

    uint32_t vector_base =
        slot_base + IMAGE_HEADER_SIZE;

    const volatile uint8_t *payload =
        (const volatile uint8_t *)vector_base;

    // CRC over header fields and application
    uint32_t crc = 0xFFFFFFFFU;

    crc = crc32_update(
        crc,
        (const volatile uint8_t *)header,
        offsetof(image_header_t, crc32)
    );

    crc = crc32_update(crc, payload, size);
    crc ^= 0xFFFFFFFFU;

    if (crc != header->crc32) {
        return "CRC32 mismatch";
    }

    // validate application vector table
    const volatile uint32_t *vectors = (const volatile uint32_t *)vector_base;

    uint32_t app_sp = vectors[0];
    uint32_t app_reset = vectors[1];
    uint32_t reset_addr = app_reset & ~1U;

    if (app_sp <= 0x20000000UL ||
        app_sp > 0x20400000UL ||
        (app_sp & 7U) != 0) {
        return "Invalid stack pointer";
    }

    if (!(app_reset & 1U) ||
        reset_addr < vector_base + 64U ||
        reset_addr > vector_base + size - 2U) {
        return "Invalid reset handler";
    }

    return NULL;
}
