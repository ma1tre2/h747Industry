#include "board.h"
#include "stm32h7xx.h"

/* Simulation only. Leave the model's supply and clock configuration intact. */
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

void board_led(bool on)
{
    /* STM32H747I-DISCO LED1, PI12, active low. */
    GPIOI->BSRR = on ? GPIO_BSRR_BR12 : GPIO_BSRR_BS12;
}

void board_init(void)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOIEN | RCC_AHB4ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;
    board_led(false);
    MODIFY_REG(GPIOI->MODER, GPIO_MODER_MODE12, GPIO_MODER_MODE12_0);

    /* USART1 TX on PA9, AF7. Renode's USART1 model uses 200 MHz. */
    MODIFY_REG(GPIOA->MODER, GPIO_MODER_MODE9, GPIO_MODER_MODE9_1);
    MODIFY_REG(GPIOA->AFR[1], GPIO_AFRH_AFSEL9, 7UL << GPIO_AFRH_AFSEL9_Pos);
    USART1->CR1 = 0;
    USART1->BRR = (200000000UL + 57600UL) / 115200UL;
    USART1->CR1 = USART_CR1_TE | USART_CR1_UE;
}

void board_write(const char *text)
{
    while (*text) {
        uint32_t timeout = 100000U;
        while (!(USART1->ISR & USART_ISR_TXE_TXFNF)) {
            if (--timeout == 0U) return;
        }
        USART1->TDR = (uint8_t)*text++;
    }
}

void board_write_u32(uint32_t value)
{
    char digits[11];
    char *p = &digits[10];
    *p = '\0';
    do {
        *--p = (char)('0' + value % 10U);
        value /= 10U;
    } while (value);
    board_write(p);
}

void board_panic(const char *reason)
{
    __disable_irq();
    board_led(true);
    board_write("[FAULT] ");
    board_write(reason);
    board_write("\r\n");
    for (;;) __WFI();
}

void HardFault_Handler(void)
{
    board_panic("HardFault");
}
