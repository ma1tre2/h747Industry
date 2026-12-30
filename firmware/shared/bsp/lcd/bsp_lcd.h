#pragma once
#include "device_status.h"
#include <stdint.h>
/* Caller must finish SDRAM init and checks first. */
DeviceStatus BSP_LCD_Init(uint16_t *frame);
DeviceStatus BSP_LCD_Fill(unsigned x, unsigned y, unsigned width, unsigned height, uint16_t rgb565);
DeviceStatus BSP_LCD_Bars(void);
void BSP_LCD_Backlight(int enabled);
