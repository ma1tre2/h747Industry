#include "layout.h"

uint32_t boot_crc(const void *data, uint32_t size, uint32_t skip_word)
{
    const uint8_t *bytes=data;
    uint32_t crc=UINT32_MAX;
    for (uint32_t i=0; i<size; ++i) {
        crc ^= (i>=skip_word && i-skip_word<4) ? 0 : bytes[i];
        for (unsigned b=0; b<8; ++b)
            crc=(crc>>1) ^ ((crc&1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}
