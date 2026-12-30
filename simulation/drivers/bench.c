/* Independent CM7 peripheral test. Only link with the disposable Renode card. */
#include "main.h"
#include "gpio.h"
#include "spi.h"
#include "i2c.h"
#include "fmc.h"
#include "sdmmc.h"
#include "bsp_w5500.h"
#include "bsp_eeprom.h"
#include "bsp_sdnand.h"
#include "bsp_sdram.h"
#include "bsp_sdram_conf.h"
#include "bsp_lcd.h"
#include "bsp_lcd_conf.h"
#include "bsp_touch.h"
#include <string.h>

volatile uint32_t results[20];
static uint8_t buf[512], copy[512];

void _init(void) {}
void SysTick_Handler(void) { HAL_IncTick(); }
void Error_Handler(void) { results[0]=0xee; for (;;) __WFI(); }
/* The bench has fixed clocks and no PLL model. */
HAL_StatusTypeDef __wrap_HAL_RCCEx_PeriphCLKConfig(RCC_PeriphCLKInitTypeDef *clk)
{
    (void)clk;
    return HAL_OK;
}
uint32_t __wrap_HAL_RCCEx_GetPeriphCLKFreq(uint64_t clk)
{
    return clk==RCC_PERIPHCLK_SDMMC ? 50000000 : 100000000;
}

int main(void)
{
    SystemCoreClock=400000000;
    HAL_InitTick(15);
    for (unsigned i=0;i<20;i++) results[i]=0xff;
    results[0]=1;
    MX_GPIO_Init();
    MX_SPI1_Init();
    const WizNetwork net={.ip={192,0,2,100},.mask={255,255,255,0},.mac={2,0,0,0,0,1}};
    uint8_t ip[4]={192,0,2,10};
    results[1]=BSP_W5500_Init(&net);
    results[2]=BSP_W5500_Connect(3600,ip,5001);
    uint16_t n=0;
    results[3]=BSP_W5500_Receive(copy,16,&n);
    if (n==5 && !memcmp(copy,"PING\n",5))
        results[4]=BSP_W5500_Send((const uint8_t *)"PONG\n",5);

    results[0]=2;
    MX_I2C4_Init();
    for (unsigned i=0;i<512;i++) buf[i]=(uint8_t)(i*7+3);
    results[5]=BSP_EEPROM_Write(1789,buf,35);
    results[6]=BSP_EEPROM_Read(1789,copy,35);
    results[7]=memcmp(copy,buf,35)!=0;
    results[0]=3;
    MX_SDMMC2_SD_Init();
    uint32_t sectors=0;
    results[8]=BSP_SD_Init(&sectors);
    /* Never run a write test on an unmarked card. */
    if (sectors==16384 && BSP_SD_Read(7,1,copy)==DEV_OK &&
        !memcmp(copy,"H747-SCRATCH",12)) {
        results[9]=BSP_SD_Write(7,1,buf);
        memset(copy,0,sizeof copy);
        results[10]=BSP_SD_Read(7,1,copy);
        results[11]=memcmp(copy,buf,512)!=0;
    }
    results[0]=4;
    MX_FMC_Init();
    results[12]=BSP_SDRAM_Init();
    results[13]=BSP_SDRAM_Check((volatile uint32_t *)RAM_BASE_ADDR,RAM_BYTES);
    results[0]=5;
    TouchType kind;
    results[14]=BSP_Touch_Init(&kind);
    results[0]=6;
    if (!results[13]) {
        results[15]=BSP_LCD_Init((uint16_t *)LCD_FRAME_ADDR);
        results[16]=BSP_LCD_Bars();
        BSP_LCD_Backlight(1);
    }
    results[0]=7;
    for (;;) {
        TouchPoint point;
        if (BSP_Touch_Read(&point)==DEV_OK) {
            if (point.pressed) {
                results[17]=point.x;
                results[18]=point.y;
            } else results[19]=0;
        }
        HAL_Delay(20);
    }
}
