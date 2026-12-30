#include <assert.h>
#include <string.h>
#include "bsp_w5500.h"
#include "device_port.h"

static uint8_t regs[4][2048];
static bool stuck, bad_version;
void port_wait_ms(uint32_t ms) { assert(ms==1); }
void port_wiz_reset(void)
{
    memset(regs,0,sizeof regs);
    regs[0][0x39]=bad_version ? 0xff : 4;
    regs[1][32]=8;
    regs[1][36]=0xff;
    regs[1][37]=0xff;
}
DeviceStatus port_wiz_transfer(uint8_t b,uint16_t a,const uint8_t *tx,uint8_t *rx,uint16_t n)
{
    assert(b<4 && (!!tx != !!rx));
    uint8_t *s=regs[1];
    if (b==1 && tx && a==2) { s[2]&=~tx[0]; return DEV_OK; }
    for (unsigned i=0; i<n; i++) {
        if (tx) regs[b][(a+i)%2048]=tx[i];
        else rx[i]=regs[b][(a+i)%2048];
    }
    if (b==1 && tx && a==1 && !stuck) {
        switch(s[1]) {
        case 1: s[3]=0x13; break;
        case 4: s[3]=0x17; break;
        case 16: s[3]=0; break;
        case 32: s[2]|=16; break;
        case 64: s[39]=0; break;
        default: assert(0);
        }
        s[1]=0;
    }
    return DEV_OK;
}
int main(void)
{
    WizNetwork net={.ip={10,0,0,1}};
    uint8_t ip[4]={10,0,0,2}, p[2]={9,8};
    uint16_t count;
    bad_version=true;
    assert(BSP_W5500_Init(&net)==DEV_NO_DEVICE);
    bad_version=false;
    assert(BSP_W5500_Init(&net)==DEV_OK && regs[0][15]==10);
    assert(BSP_W5500_Connect(3500,ip,5001)==DEV_NOT_READY);
    regs[0][0x2e]=1;
    assert(BSP_W5500_Connect(3500,ip,5001)==DEV_OK && regs[1][15]==2);
    assert(BSP_W5500_Send(p,2)==DEV_OK && regs[2][2047]==9 && regs[2][0]==8 && regs[1][37]==1);
    regs[1][32]=0;
    assert(BSP_W5500_Send(p,2)==DEV_BUSY);
    regs[1][39]=2;
    regs[3][0]=5;
    assert(BSP_W5500_Receive(p,2,&count)==DEV_OK && count==2 && p[0]==5 && regs[1][41]==2);
    assert(BSP_W5500_Receive(p,2,&count)==DEV_NOT_READY && !count);
    stuck=true;
    assert(BSP_W5500_Close()==DEV_TIMEOUT);
}
