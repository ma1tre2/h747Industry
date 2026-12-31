#include "layout.h"
#include <stddef.h>

uint32_t image_release(unsigned core, unsigned slot)
{
    if ((core!=7 && core!=4) || slot>=NO_SLOT) return 0;
    uint32_t base=slot_base(core,slot);
    const uint32_t *vectors=(const uint32_t *)(uintptr_t)base;
    const ImageHeader *h=(const ImageHeader *)(uintptr_t)(base+HEADER_OFFSET);
    if (h->magic!=IMAGE_MAGIC || h->schema!=1 || h->core!=core ||
        h->slot!=slot || h->base!=base || !h->release ||
        h->size<=HEADER_OFFSET+sizeof *h || h->size>SLOT_BYTES ||
        vectors[0]!=(core==7 ? RAM7 : RAM4)+RAM_BYTES_CPU ||
        !(vectors[1]&1) || vectors[1]<base+HEADER_OFFSET+sizeof *h ||
        vectors[1]>=base+h->size) return 0;
    return boot_crc(vectors,h->size,HEADER_OFFSET+offsetof(ImageHeader,crc))==h->crc
        ? h->release : 0;
}
