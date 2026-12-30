#include "main.h"
#include "usart.h"
#include "adc.h"
#include "gpio.h"
#include "bsp_rs485.h"
#include "bsp_water.h"
#include "bsp_climate.h"

volatile uint32_t samples[7];

void _init(void) {}
void SysTick_Handler(void) { HAL_IncTick(); }
void Error_Handler(void) { samples[0]=0xee; for (;;) __WFI(); }
HAL_StatusTypeDef __wrap_HAL_RCCEx_PeriphCLKConfig(RCC_PeriphCLKInitTypeDef *clk)
{
    (void)clk;
    return HAL_OK;
}
uint32_t __wrap_HAL_RCCEx_GetPeriphCLKFreq(uint64_t clk)
{
    return clk==RCC_PERIPHCLK_ADC ? 50000000 : 100000000;
}

int main(void)
{
    /* RCC is memory in this fixture. Supply the register state normally
       configured by CM7 before releasing the M4, including the APB2 divider. */
    RCC->PLLCKSELR=RCC_PLLSOURCE_HSE | (5U<<RCC_PLLCKSELR_DIVM1_Pos);
    RCC->PLL1DIVR=159U | (1U<<RCC_PLL1DIVR_P1_Pos) | (15U<<RCC_PLL1DIVR_Q1_Pos);
    RCC->CFGR=RCC_CFGR_SWS_PLL1;
    RCC->D1CFGR=RCC_HCLK_DIV2;
    RCC->D2CFGR=RCC_APB2_DIV2;
    SystemCoreClockUpdate();
    HAL_InitTick(15);
    samples[0]=1;
    MX_GPIO_Init();
    MX_ADC1_Init();
    MX_USART6_UART_Init();
    ClimateSample climate={0};
    WaterSample water={0};
    if (BSP_RS485_Init()!=RS485_OK) Error_Handler();
    samples[4]=BSP_Climate_Read(&climate,NULL);
    samples[5]=climate.temperature_x10;
    samples[6]=climate.humidity_x10;
    for (;;) {
        samples[0]=BSP_Water_Read(&water);
        samples[1]=water.raw;
        samples[2]=water.millivolts;
        samples[3]=water.wet;
        HAL_Delay(10);
    }
}
