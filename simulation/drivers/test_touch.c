#include <assert.h>
#include <string.h>
#include "device_port.h"
#include "bsp_touch.h"
static uint8_t address,active,report[6];
static unsigned ack;
void port_touch_reset(uint8_t a) { active=a; }
DeviceStatus port_touch_io(uint8_t a,uint16_t reg,const uint8_t *tx,uint8_t *rx,uint16_t n)
{
    assert(a==active);
    if (a!=address) return DEV_NO_DEVICE;
    if (reg==0x8140) memcpy(rx,"911",3);
    else if (reg==0xa1) { rx[0]=0x30; rx[1]=3; }
    else if (tx) { assert(n==1 && !*tx && reg==0x814e); ++ack; }
    else { assert(reg==2 || reg==0x814e); memcpy(rx,report,n); }
    return DEV_OK;
}
int main(void)
{
    TouchType type;
    TouchPoint p;
    assert(BSP_Touch_Init(&type)==DEV_NO_DEVICE && type==TOUCH_NONE);
    address=0x5d;
    assert(BSP_Touch_Init(&type)==DEV_OK && type==TOUCH_GT911);
    assert(BSP_Touch_Read(&p)==DEV_NOT_READY && !ack);
    memcpy(report,(uint8_t[]){0x81,0,31,3,223,1},6);
    assert(BSP_Touch_Read(&p)==DEV_OK && p.pressed && p.x==799 && p.y==479 && ack==1);
    report[2]=32;
    assert(BSP_Touch_Read(&p)==DEV_RANGE && ack==2);
    report[0]=0x80;
    assert(BSP_Touch_Read(&p)==DEV_OK && !p.pressed && ack==3);
    address=0x38;
    assert(BSP_Touch_Init(&type)==DEV_OK && type==TOUCH_FT5X06);
    memcpy(report,(uint8_t[]){1,0x82,0,0x10,54},5);
    assert(BSP_Touch_Read(&p)==DEV_OK && p.pressed && p.x==512 && p.y==54);
    report[0]=0;
    assert(BSP_Touch_Read(&p)==DEV_OK && !p.pressed);
}
