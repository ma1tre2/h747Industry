#include "bsp_sdram.h"
#include "bsp_sdram_conf.h"
#include "device_port.h"

_Static_assert(RAM_REFRESH_COUNT > 40 && RAM_REFRESH_COUNT < 8192, "FMC refresh");
DeviceStatus BSP_SDRAM_Init(void)
{
    DeviceStatus rc = port_ram_command(RAM_CLOCK,1);
    if (rc != DEV_OK) return rc;
    port_wait_ms(1);
    rc = port_ram_command(RAM_PRECHARGE,1);
    if (rc == DEV_OK) rc = port_ram_command(RAM_REFRESH,8);
    if (rc == DEV_OK) rc = port_ram_command(RAM_MODE,RAM_MODE_VALUE);
    if (rc == DEV_OK) rc = port_ram_refresh(RAM_REFRESH_COUNT);
    return rc;
}

static void sync_word(volatile uint32_t *p)
{
    void *line = (void *)((uintptr_t)p & ~(uintptr_t)31);
    port_cache_sync(line,32,false);
    port_cache_sync(line,32,true);
}

DeviceStatus BSP_SDRAM_Check(volatile uint32_t *base, size_t bytes)
{
    if (!base || ((uintptr_t)base & 31) || bytes < 32 || bytes > RAM_BYTES ||
        (bytes & (bytes-1))) return DEV_INVALID;
    size_t index[26] = {0}, n = 1;
    uint32_t saved[26];
    for (size_t i=1; i<bytes/4; i*=2) index[n++] = i;
    index[n++] = bytes/4-1;
    for (size_t i=0; i<n; ++i) saved[i]=base[index[i]];
    DeviceStatus rc = DEV_OK;
    for (unsigned i=0; i<32 && rc==DEV_OK; ++i) {
        uint32_t bit = 1UL << i;
        base[0]=bit;
        sync_word(base);
        if (base[0]!=bit) rc=DEV_IO;
        base[0]=~bit;
        sync_word(base);
        if (base[0]!=~bit) rc=DEV_IO;
    }
    for (size_t i=0; i<n; ++i) {
        base[index[i]]=0xa55a0000U ^ (uint32_t)index[i];
        sync_word(base+index[i]);
    }
    for (size_t i=0; i<n; ++i)
        if (base[index[i]]!=(0xa55a0000U ^ (uint32_t)index[i])) rc=DEV_IO;
    for (size_t i=0; i<n; ++i) {
        base[index[i]]=saved[i];
        sync_word(base+index[i]);
    }
    return rc;
}
