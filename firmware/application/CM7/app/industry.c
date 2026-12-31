/* Peripheral checks. Only the slot build can commit boot metadata. */
#include "device_port.h"
#include "bsp_w5500.h"
#include "bsp_sdnand.h"
#include "bsp_eeprom.h"
#include "bsp_sdram.h"
#include "bsp_sdram_conf.h"
#include "bsp_lcd.h"
#include "bsp_lcd_conf.h"
#include "bsp_touch.h"
#ifdef SLOT_APP
#include "health.h"
#endif
#ifdef CHIPVERSE_ATLAS
#include "report.h"
#endif

volatile DeviceStatus wiz_status, eeprom_status, sd_status, ram_status, lcd_status, touch_status;
volatile TouchPoint touch_sample;
volatile TouchType touch_type;
volatile bool ethernet_link;
volatile uint32_t sector_count;
static uint8_t sector[512];

void industry_run(void)
{
    /* Documentation-only subnet and locally administered address for isolated testing. */
    const WizNetwork lab={.ip={192,0,2,100},.mask={255,255,255,0},.mac={2,0,0,0,0,1}};
    bool link=false;
    wiz_status=BSP_W5500_Init(&lab);
    if (wiz_status==DEV_OK) wiz_status=BSP_W5500_Link(&link);
    ethernet_link=link;
    port_report("W5500",wiz_status);
    uint8_t byte;
    eeprom_status=BSP_EEPROM_Read(2047,&byte,1);
    port_report("EEPROM",eeprom_status);
    uint32_t n=0;
    sd_status=BSP_SD_Init(&n);
    sector_count=n;
    if (sd_status==DEV_OK) sd_status=BSP_SD_Read(0,1,sector);
    port_report("SD",sd_status);
    ram_status=BSP_SDRAM_Init();
    if (ram_status==DEV_OK) ram_status=BSP_SDRAM_Check((volatile uint32_t *)RAM_BASE_ADDR,RAM_BYTES);
    port_report("SDRAM",ram_status);
    lcd_status=DEV_NOT_READY;
    if (ram_status==DEV_OK) lcd_status=BSP_LCD_Init((uint16_t *)LCD_FRAME_ADDR);
    if (lcd_status==DEV_OK) lcd_status=BSP_LCD_Bars();
    if (lcd_status==DEV_OK) BSP_LCD_Backlight(1);
    port_report("LCD",lcd_status);
    TouchType type;
    touch_status=BSP_Touch_Init(&type);
    touch_type=type;
    port_report("TOUCH",touch_status);
#ifdef SLOT_APP
    app_ready(eeprom_status==DEV_OK);
#endif
    for (;;) {
        TouchPoint point;
        if (type!=TOUCH_NONE) {
            touch_status=BSP_Touch_Read(&point);
            if (touch_status==DEV_OK) {
                touch_sample=point;
#ifdef CHIPVERSE_ATLAS
                atlas_report_touch(point);
#endif
            }
        }
#ifdef CHIPVERSE_ATLAS
        atlas_report_sample();
#endif
        port_wait_ms(20);
    }
}
