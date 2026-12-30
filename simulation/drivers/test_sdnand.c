#include <assert.h>
#include <string.h>
#include "device_port.h"
#include "bsp_sdnand.h"
static uint8_t disk[4][512];
static unsigned clean,invalid;
static bool fail;
DeviceStatus port_sd_info(uint32_t *n) { *n=4; return DEV_OK; }
void port_cache_sync(void *p,size_t n,bool invalidate)
{
    assert(!((uintptr_t)p%32) && n==512);
    if (invalidate) ++invalid; else ++clean;
}
DeviceStatus port_sd_io(bool write,uint32_t sector,uint8_t *p,uint32_t timeout)
{
    assert(timeout && sector<4);
    if (fail) return DEV_TIMEOUT;
    if (write) memcpy(disk[sector],p,512);
    else memcpy(p,disk[sector],512);
    return DEV_OK;
}
int main(void)
{
    uint8_t data[1025],out[1025];
    uint32_t n;
    assert(BSP_SD_Read(0,1,out)==DEV_NOT_READY);
    assert(BSP_SD_Init(&n)==DEV_OK && n==4);
    memset(data,0xa5,sizeof data);
    data[980]=9;
    assert(BSP_SD_Write(2,2,data+1)==DEV_OK && clean==2);
    assert(BSP_SD_Read(2,2,out+1)==DEV_OK && invalid==4 && !memcmp(out+1,data+1,1024));
    assert(BSP_SD_Write(3,2,data)==DEV_RANGE && !disk[0][0]);
    assert(BSP_SD_Read(1,UINT32_MAX,out)==DEV_RANGE);
    fail=true;
    assert(BSP_SD_Read(0,1,out)==DEV_TIMEOUT);
    assert(BSP_SD_Read(0,1,out)==DEV_NOT_READY);
}
