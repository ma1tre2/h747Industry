/* ChipVerse Atlas direct boot. The graphical simulator starts both cores. */
#include "main.h"
#ifdef CORE_CM7
#include "usart.h"
#endif

void atlas_system_init(void)
{
    extern const uint32_t g_pfnVectors[];
    SCB->VTOR = (uint32_t)g_pfnVectors;
    SCB->CPACR |= 0xFU << 20;
    __DSB();
    __ISB();
}

HAL_StatusTypeDef __wrap_HAL_RCCEx_PeriphCLKConfig(RCC_PeriphCLKInitTypeDef *clock)
{
    (void)clock;
    return HAL_OK;
}

uint32_t __wrap_HAL_RCCEx_GetPeriphCLKFreq(uint64_t peripheral)
{
    return peripheral == RCC_PERIPHCLK_SDMMC ? 50000000U : 100000000U;
}

uint32_t __wrap_HAL_RCC_GetPCLK2Freq(void)
{
    return 200000000U;
}

#ifdef CORE_CM7
void atlas_uart_init(void)
{
    static const uint8_t greeting[] = "[CM7] Atlas start\r\n";
    MX_USART1_UART_Init();
    HAL_UART_Transmit(&huart1, greeting, sizeof greeting - 1, 50);
}
#endif
