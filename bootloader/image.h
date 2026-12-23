#ifndef IMAGE_H
#define IMAGE_H

#include <stdint.h>

#define IMAGE_MAGIC       0x31474D49UL
#define IMAGE_HEADER_SIZE 256U

#define SLOT_A_BASE 0x00010000UL
#define SLOT_B_BASE 0x00090000UL
#define APP_SLOT_SIZE     (512U * 1024U)

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t image_size;
    uint32_t crc32;
} image_header_t;

// Returns NULL on success or error message
const char *image_validate(uint32_t slot_base, uint32_t slot_size);

#endif
