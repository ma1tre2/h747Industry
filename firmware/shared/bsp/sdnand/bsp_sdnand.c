#include "bsp_sdnand.h"
#include "bsp_sdnand_conf.h"
#include "device_port.h"
#include <string.h>
#include <stdatomic.h>

/* On H747 IDMA cannot use the stack in DTCM. Reserve a separate AXI SRAM buffer. */
#ifdef CORE_CM7
__attribute__((section(".sd_dma")))
#endif
static _Alignas(SD_CACHE_LINE) uint8_t bounce[SD_BLOCK_BYTES];
static atomic_flag busy = ATOMIC_FLAG_INIT;
static uint32_t capacity;

DeviceStatus BSP_SD_Init(uint32_t *sectors)
{
    if (!sectors) return DEV_INVALID;
    if (atomic_flag_test_and_set(&busy)) return DEV_BUSY;
    uint32_t n = 0;
    DeviceStatus rc = port_sd_info(&n);
    if (!n && rc == DEV_OK) rc = DEV_NO_DEVICE;
    *sectors = capacity = rc == DEV_OK ? n : 0;
    atomic_flag_clear(&busy);
    return rc;
}

static DeviceStatus transfer(uint32_t first, uint32_t count, const uint8_t *tx, uint8_t *rx)
{
    if ((!tx && !rx) || !count) return DEV_INVALID;
    if (atomic_flag_test_and_set(&busy)) return DEV_BUSY;
    DeviceStatus rc = DEV_OK;
    if (!capacity) rc = DEV_NOT_READY;
    else if (first >= capacity || count > capacity-first || count > UINT32_MAX/SD_BLOCK_BYTES)
        rc = DEV_RANGE;
    for (uint32_t i=0; rc==DEV_OK && i<count; ++i) {
        if (tx) memcpy(bounce, tx+i*SD_BLOCK_BYTES, SD_BLOCK_BYTES);
        port_cache_sync(bounce,SD_BLOCK_BYTES,rx != NULL);
        rc = port_sd_io(tx != NULL,first+i,bounce,SD_IO_MS);
        if (rc != DEV_OK) {
            capacity = 0; /* caller must recheck the medium before retrying */
            break;
        }
        if (rx) {
            port_cache_sync(bounce,SD_BLOCK_BYTES,true);
            memcpy(rx+i*SD_BLOCK_BYTES,bounce,SD_BLOCK_BYTES);
        }
    }
    atomic_flag_clear(&busy);
    return rc;
}

DeviceStatus BSP_SD_Read(uint32_t first, uint32_t count, void *buffer)
{
    return transfer(first,count,NULL,buffer);
}

DeviceStatus BSP_SD_Write(uint32_t first, uint32_t count, const void *buffer)
{
    return transfer(first,count,buffer,NULL);
}
