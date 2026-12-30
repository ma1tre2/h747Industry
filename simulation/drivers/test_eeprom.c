#include <assert.h>
#include <string.h>
#include "bsp_eeprom.h"
#include "device_port.h"
static uint8_t mem[2048];
static unsigned writes, reads, busy;
void port_wait_ms(uint32_t ms) { assert(ms==1); }
DeviceStatus port_ee_ready(uint8_t a)
{
    assert(a>=0x50 && a<0x58);
    if (busy) { --busy; return DEV_BUSY; }
    return DEV_OK;
}
DeviceStatus port_ee_access(uint8_t a,uint8_t off,const uint8_t *tx,uint8_t *rx,uint16_t n)
{
    assert(a>=0x50 && a<0x58 && off+n<=256);
    uint8_t *p=mem+256*(a-0x50)+off;
    if (tx) { assert(off%16+n<=16); memcpy(p,tx,n); ++writes; }
    else { memcpy(rx,p,n); ++reads; }
    return DEV_OK;
}
int main(void)
{
    uint8_t a[35], b[35];
    for (unsigned i=0; i<sizeof a; ++i) a[i]=i+1;
    busy=2;
    assert(BSP_EEPROM_Write(1789,a,35)==DEV_OK && writes==3);
    assert(BSP_EEPROM_Read(1789,b,35)==DEV_OK && reads==2 && !memcmp(a,b,35));
    assert(BSP_EEPROM_Write(2047,a,2)==DEV_RANGE && writes==3);
    assert(BSP_EEPROM_Read(2047,b,SIZE_MAX)==DEV_RANGE);
    busy=100;
    assert(BSP_EEPROM_Write(2047,a,1)==DEV_TIMEOUT);
}
