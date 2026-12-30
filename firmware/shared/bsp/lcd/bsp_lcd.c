#include "bsp_lcd.h"
#include "bsp_lcd_conf.h"
#include "device_port.h"

static uint16_t *pixels;
_Static_assert(LCD_WIDTH%16==0, "align each row to cache lines");

DeviceStatus BSP_LCD_Init(uint16_t *frame)
{
    if (!frame || ((uintptr_t)frame & 31)) return DEV_INVALID;
#ifdef CORE_CM7
    if ((uintptr_t)frame != LCD_FRAME_ADDR) return DEV_INVALID;
#endif
    port_display_backlight(false);
    pixels = NULL;
    for (unsigned i=0; i<LCD_WIDTH*LCD_HEIGHT; ++i) frame[i]=0;
    port_cache_sync(frame,LCD_FRAME_BYTES,false);
    DeviceStatus rc = port_display_start();
    if (rc==DEV_OK) pixels=frame;
    return rc;
}

DeviceStatus BSP_LCD_Fill(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t color)
{
    if (!pixels) return DEV_NOT_READY;
    if (x>=LCD_WIDTH || y>=LCD_HEIGHT || !w || !h ||
        w>LCD_WIDTH-x || h>LCD_HEIGHT-y) return DEV_RANGE;
    for (unsigned row=y; row<y+h; ++row) {
        uint16_t *line = pixels + row*LCD_WIDTH;
        for (unsigned col=x; col<x+w; ++col) line[col]=color;
        unsigned start=x & ~15U, end=(x+w+15U) & ~15U;
        port_cache_sync(line+start,(end-start)*2U,false);
    }
    return DEV_OK;
}

DeviceStatus BSP_LCD_Bars(void)
{
    static const uint16_t colors[] = {0xffff,0xffe0,0x07ff,0x07e0,0xf81f,0xf800,0x001f,0};
    for (unsigned i=0; i<8; ++i) {
        DeviceStatus rc=BSP_LCD_Fill(i*LCD_WIDTH/8,0,LCD_WIDTH/8,LCD_HEIGHT,colors[i]);
        if (rc!=DEV_OK) return rc;
    }
    return DEV_OK;
}

void BSP_LCD_Backlight(int enabled)
{
    port_display_backlight(pixels && enabled);
}
