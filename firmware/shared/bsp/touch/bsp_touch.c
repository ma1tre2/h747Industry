#include "bsp_touch.h"
#include "bsp_touch_conf.h"
#include "bsp_lcd_conf.h"
#include "device_port.h"

static uint8_t addr;
DeviceStatus BSP_Touch_Init(TouchType *type)
{
    if (!type) return DEV_INVALID;
    *type=TOUCH_NONE;
    addr=0;
    uint8_t id[3];
    const uint8_t gt[] = { TOUCH_GT_HIGH, TOUCH_GT_LOW };
    for (unsigned i=0; i<sizeof gt; ++i) {
        port_touch_reset(gt[i]);
        DeviceStatus rc=port_touch_io(gt[i],0x8140,NULL,id,3);
        if (rc==DEV_TIMEOUT) return rc;
        if (rc==DEV_OK && id[0]=='9' && id[1]=='1' && id[2]=='1') {
            addr=gt[i];
            *type=TOUCH_GT911;
            return DEV_OK;
        }
    }
    port_touch_reset(TOUCH_FT);
    DeviceStatus rc=port_touch_io(TOUCH_FT,0xa1,NULL,id,2);
    if (rc!=DEV_OK) return rc;
    if (!((id[0]==0x30 && id[1]==3) || id[1]==1 || id[1]==2)) return DEV_NO_DEVICE;
    addr=TOUCH_FT;
    *type=TOUCH_FT5X06;
    return DEV_OK;
}

DeviceStatus BSP_Touch_Read(TouchPoint *point)
{
    if (!point) return DEV_INVALID;
    if (!addr) return DEV_NOT_READY;
    TouchPoint p={0};
    uint8_t data[6];
    DeviceStatus rc;
    unsigned n;
    if (addr == TOUCH_FT) {
        rc=port_touch_io(addr,0x02,NULL,data,5);
        if (rc!=DEV_OK) return rc;
        n=data[0]&15;
        if (n && (data[1]>>6)!=1) {
            p.x=((data[1]&15)<<8)|data[2];
            p.y=((data[3]&15)<<8)|data[4];
            p.pressed=true;
        }
    } else {
        rc=port_touch_io(addr,0x814e,NULL,data,6);
        if (rc!=DEV_OK) return rc;
        if (!(data[0]&0x80)) return DEV_NOT_READY;
        n=data[0]&15;
        if (n) {
            p.x=data[2]|(data[3]<<8);
            p.y=data[4]|(data[5]<<8);
            p.pressed=true;
        }
        const uint8_t clear=0;
        rc=port_touch_io(addr,0x814e,&clear,NULL,1);
        if (rc!=DEV_OK) return rc;
    }
    if (n>TOUCH_MAX_POINTS || p.x>=LCD_WIDTH || p.y>=LCD_HEIGHT) return DEV_RANGE;
    *point=p;
    return DEV_OK;
}
