#include "platform.h"
#include "stm32h7xx.h"

/* ChipVerse owns clock and power setup for these simulation images. */
void ExitRun0Mode(void) {}
void _init(void) {}

void SystemInit(void)
{
    extern const uint32_t g_pfnVectors[];
    SCB->VTOR = (uint32_t)g_pfnVectors;
    SCB->CPACR |= (0xFUL << 20);
    __DSB();
    __ISB();
}

void hal_idle(void) { __WFI(); }
void hal_disable_interrupts(void) { __disable_irq(); }

#ifdef CORE_CM7
void hal_gpio_i_write(unsigned pin, bool high)
{
    GPIOI->BSRR = 1UL << (high ? pin : pin + 16U);
}

void hal_gpio_i_output(unsigned pin, bool high)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOIEN;
    (void)RCC->AHB4ENR;
    hal_gpio_i_write(pin, high);
    MODIFY_REG(GPIOI->MODER, 3UL << (2U * pin), 1UL << (2U * pin));
}

void hal_usart1_init(uint32_t baud)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;
    MODIFY_REG(GPIOA->MODER, GPIO_MODER_MODE9, GPIO_MODER_MODE9_1);
    MODIFY_REG(GPIOA->AFR[1], GPIO_AFRH_AFSEL9, 7UL << GPIO_AFRH_AFSEL9_Pos);
    USART1->CR1 = 0;
    USART1->BRR = (200000000UL + baud / 2U) / baud;
    USART1->CR1 = USART_CR1_TE | USART_CR1_UE;
}

bool hal_usart1_tx(uint8_t byte)
{
    uint32_t timeout = 100000U;
    while (!(USART1->ISR & USART_ISR_TXE_TXFNF)) {
        if (--timeout == 0U) return false;
    }
    USART1->TDR = byte;
    return true;
}
#endif
