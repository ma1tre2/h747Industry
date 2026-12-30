#include <assert.h>
#include "bsp_sdram.h"
#include "bsp_sdram_conf.h"
#include "device_port.h"
static _Alignas(32) uint32_t ram[RAM_BYTES/4];
static int step;
static bool corrupt;
DeviceStatus port_ram_command(RamCommand cmd,unsigned n)
{
    const unsigned expected[]={1,1,8,0x220};
    assert((int)cmd==step && n==expected[step]);
    ++step;
    return DEV_OK;
}
DeviceStatus port_ram_refresh(unsigned n) { assert(step==4 && n==1542); return DEV_OK; }
void port_wait_ms(uint32_t t) { assert(step==1 && t>=1); }
void port_cache_sync(void *p,size_t bytes,bool invalidate)
{
    assert(bytes==32 && !((uintptr_t)p%32));
    if (corrupt && invalidate) { ram[0]^=1; corrupt=false; }
}
int main(void)
{
    assert(BSP_SDRAM_Init()==DEV_OK);
    ram[0]=27;
    ram[RAM_BYTES/4-1]=11;
    assert(BSP_SDRAM_Check(ram,sizeof ram)==DEV_OK && ram[RAM_BYTES/4-1]==11);
    corrupt=true;
    assert(BSP_SDRAM_Check(ram,sizeof ram)==DEV_IO && ram[0]==27);
    assert(BSP_SDRAM_Check(ram,17)==DEV_INVALID);
}
