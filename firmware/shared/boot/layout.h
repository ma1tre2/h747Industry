#pragma once
#include <stdint.h>

/* Also parsed by slots.py. All ends are exclusive. */
#define BANK7         0x08000000
#define BANK4         0x08100000
#define SECTOR_BYTES  0x00020000
#define SLOT_BYTES    0x00060000
#define OFFSET_A      0x00020000
#define OFFSET_B      0x000A0000
#define RAM7          0x20000000
#define RAM4          0x30000000
#define RAM_BYTES_CPU 0x00020000
#define DMA_START     0x24000000
#define DMA_BYTES     0x00080000
#define D3_START      0x38000000
#define RSC_START     0x38000000
#define RING0         0x38001000
#define RING1         0x38002000
#define POOL_START    0x38003000
#define SHARED_START  0x3800F000
#define HANDOFF_START 0x3800F000
#define USER_START    0x3800F100
#define D3_END        0x38010000
#define HEADER_OFFSET 0x400
#define IMAGE_MAGIC   0x4837494D

enum { SLOT_A, SLOT_B, NO_SLOT };
static inline uint32_t slot_base(unsigned core, unsigned slot)
{
    return (core == 7 ? BANK7 : BANK4) + (slot == SLOT_A ? OFFSET_A : OFFSET_B);
}
typedef struct {
    uint32_t magic, core, slot, base, size, release, schema, crc;
} ImageHeader;
_Static_assert(sizeof(ImageHeader)==32, "image ABI");

uint32_t boot_crc(const void *data, uint32_t size, uint32_t skip_word);
uint32_t image_release(unsigned core, unsigned slot);
