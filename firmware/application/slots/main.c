#include "main.h"
#include "handoff.h"
#include "health.h"
#ifndef BOOT_SIM
#include "gpio.h"
#include "usart.h"
#ifdef CORE_CM7
#include "fmc.h"
#include "spi.h"
#include "sdmmc.h"
#else
#include "adc.h"
#endif
#endif

/* Sealed by the build after linking, read through the mapped Flash address. */
const ImageHeader image_placeholder __attribute__((section(".image")))={0};
static Selection current;

#ifdef CORE_CM7
bool app_request_trial(unsigned slot, unsigned attempts)
{
    return handoff.status7==2 && boot_request(&current,slot,attempts);
}
#endif

void app_ready(bool healthy)
{
    bool ok=healthy && health_exchange(&current);
#ifdef CORE_CM7
    if (ok && current.trial) {
        ok=boot_confirm(&current);
        if (ok) {
            ++current.sequence;
            current.trial=0;
        }
    }
    handoff.status7=ok ? 2 : 0xe3;
#ifndef BOOT_SIM
    if (!ok && current.trial) NVIC_SystemReset();
#endif
#else
    handoff.status4=ok ? 2 : 0xe3;
#endif
}

int main(void)
{
    __DMB();
    current=handoff.selected;
    extern char flash_base;
#ifdef CORE_CM7
    const unsigned core=7;
    handoff.status7=1;
#else
    const unsigned core=4;
    handoff.status4=1;
#endif
    if (handoff.command!=GO || current.slot>=NO_SLOT ||
        slot_base(core,current.slot)!=(uintptr_t)&flash_base ||
        !current.release || current.release!=image_release(core,current.slot)) Error_Handler();
    platform_init();
#ifdef BOOT_SIM
    extern void exercise_app(void);
    exercise_app();
#else
    MX_GPIO_Init();
#ifdef CORE_CM7
    MX_FMC_Init();
    MX_SDMMC2_SD_Init();
    MX_SPI1_Init();
    MX_USART1_UART_Init();
#else
    MX_ADC1_Init();
    MX_USART6_UART_Init();
#endif
    extern void industry_run(void);
    industry_run();
#endif
    Error_Handler();
}
