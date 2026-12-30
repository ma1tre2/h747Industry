#include <assert.h>
#include "bsp_lcd.h"
#include "bsp_lcd_conf.h"
#include "device_port.h"
static _Alignas(32) uint16_t frame[LCD_WIDTH*LCD_HEIGHT];
static bool light;
void port_cache_sync(void *p,size_t n,bool invalidate)
{
    assert(!invalidate && !((uintptr_t)p%32) && !(n%32));
    assert((uint16_t *)p>=frame && (uint16_t *)p+n/2<=frame+LCD_WIDTH*LCD_HEIGHT);
}
DeviceStatus port_display_start(void) { assert(!light); return DEV_OK; }
void port_display_backlight(bool on) { light=on; }
int main(void)
{
    assert(BSP_LCD_Bars()==DEV_NOT_READY);
    assert(BSP_LCD_Init(frame)==DEV_OK && BSP_LCD_Bars()==DEV_OK);
    BSP_LCD_Backlight(1);
    assert(light);
    const uint16_t colors[]={65535,65504,2047,2016,63519,63488,31,0};
    for (unsigned i=0;i<LCD_WIDTH*LCD_HEIGHT;i++) assert(frame[i]==colors[(i%800)/100]);
    assert(BSP_LCD_Fill(799,479,2,1,0)==DEV_RANGE);
    assert(BSP_LCD_Fill(799,479,1,1,9)==DEV_OK && frame[383999]==9);
}
