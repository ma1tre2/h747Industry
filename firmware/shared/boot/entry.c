#include "main.h"
#include "handoff.h"
#ifdef CORE_CM7
#include "i2c.h"
#endif

volatile Handoff handoff __attribute__((section(".handoff")));
extern char flash_base;
void slot_system_init(void)
{
    SCB->CPACR |= 0xfUL<<20;
    SCB->VTOR=(uintptr_t)&flash_base;
    __DSB();
    __ISB();
}

void _init(void) {}
void SysTick_Handler(void) { HAL_IncTick(); }

void Error_Handler(void)
{
    __disable_irq();
    for (;;) __WFI();
}

#ifdef BOOT_SIM
uint32_t __wrap_HAL_RCC_GetPCLK2Freq(void) { return 200000000; }
HAL_StatusTypeDef __wrap_HAL_RCCEx_PeriphCLKConfig(RCC_PeriphCLKInitTypeDef *clk)
{
    (void)clk;
    return HAL_OK;
}
uint32_t __wrap_HAL_RCCEx_GetPeriphCLKFreq(uint64_t clk)
{
    (void)clk;
    return 100000000;
}
#endif

void platform_init(void)
{
    __enable_irq();
#ifdef BOOT_SIM
#ifdef CORE_CM7
    SystemCoreClock=400000000;
#else
    SystemCoreClock=200000000;
#endif
    if (HAL_InitTick(15)!=HAL_OK) Error_Handler();
#else
    SystemCoreClockUpdate();
    if (HAL_Init()!=HAL_OK) Error_Handler();
#if defined(CORE_CM7) && !defined(SLOT_APP)
    extern void SystemClock_Config(void);
    SystemClock_Config();
#endif
#endif
#ifdef CORE_CM7
    MX_I2C4_Init();
#endif
}

void jump_to(uint32_t base)
{
    const uint32_t *v=(const uint32_t *)base;
    __disable_irq();
    SysTick->CTRL=0;
    SysTick->VAL=0;
    SCB->ICSR=SCB_ICSR_PENDSTCLR_Msk|SCB_ICSR_PENDSVCLR_Msk;
    for (unsigned i=0;i<sizeof NVIC->ICER/sizeof NVIC->ICER[0];++i) {
        NVIC->ICER[i]=UINT32_MAX;
        NVIC->ICPR[i]=UINT32_MAX;
    }
    SCB->VTOR=base;
    __set_BASEPRI(0);
    __set_CONTROL(0);
    __DSB();
    __ISB();
    __asm volatile("msr msp, %0\n bx %1" :: "r"(v[0]),"r"(v[1]) : "memory");
    __builtin_unreachable();
}
