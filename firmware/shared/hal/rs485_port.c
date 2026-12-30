#include "rs485_port.h"
#include "bsp_rs485_conf.h"
#include "stm32h7xx.h"

#ifndef CORE_CM4
#error "Only CM4 owns USART6"
#endif

/* Standalone CM4 uses SysTick. Replace this clock adapter when enabling RTOS. */
static volatile uint32_t milliseconds;
void SysTick_Handler(void) { ++milliseconds; }
uint32_t rs485_port_ms(void) { return milliseconds; }

static void level(GPIO_TypeDef *port, unsigned pin, bool high)
{
    port->BSRR = 1UL << (high ? pin : pin + 16U);
}

void rs485_port_de(bool high)  { level(GPIOG, RS485_DE_PG, high); }
void rs485_port_nre(bool high) { level(GPIOA, RS485_NRE_PA, high); }

static void configure(GPIO_TypeDef *port, unsigned pin, unsigned mode)
{
    unsigned shift = pin * 2U;
    CLEAR_BIT(port->OTYPER, 1UL << pin);
    CLEAR_BIT(port->OSPEEDR, 3UL << shift);
    CLEAR_BIT(port->PUPDR, 3UL << shift);
    if (mode == 2U) {
        unsigned af_shift = (pin % 8U) * 4U;
        MODIFY_REG(port->AFR[pin / 8U], 15UL << af_shift, RS485_AF << af_shift);
    }
    MODIFY_REG(port->MODER, 3UL << shift, mode << shift);
}

bool rs485_port_init(void)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOAEN | RCC_AHB4ENR_GPIOGEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART6EN;
    (void)RCC->APB2ENR;
    rs485_port_de(false);
    rs485_port_nre(false);
    configure(GPIOG, RS485_DE_PG, 1);
    configure(GPIOA, RS485_NRE_PA, 1);
    configure(GPIOG, RS485_TX_PG, 2);
    configure(GPIOG, RS485_RX_PG, 2);
    USART6->CR1 = 0;
    USART6->CR2 = 0;
    USART6->CR3 = 0;
    USART6->PRESC = 0;
    USART6->BRR = (RS485_PCLK2_HZ + RS485_BAUD / 2U) / RS485_BAUD;
    USART6->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
    rs485_port_clear();
    return SysTick_Config(RS485_CORE_HZ / 1000U) == 0U;
}

uint32_t rs485_port_status(void)
{
    uint32_t s = USART6->ISR;
    uint32_t flags = 0;
    if (s & USART_ISR_TXE_TXFNF) flags |= PORT_TX_READY;
    if (s & USART_ISR_TC) flags |= PORT_TC;
    if (s & USART_ISR_RXNE_RXFNE) flags |= PORT_RX_READY;
    if (s & (USART_ISR_PE | USART_ISR_FE | USART_ISR_NE | USART_ISR_ORE))
        flags |= PORT_ERROR;
    return flags;
}

void rs485_port_clear(void)
{
    USART6->RQR = USART_RQR_RXFRQ;
    uint32_t errors = USART6->ISR & (USART_ISR_PE | USART_ISR_FE | USART_ISR_NE | USART_ISR_ORE);
    if (errors) USART6->ICR = errors; /* PE/FE/NE/ORE have matching clear bits. */
}

void rs485_port_write(uint8_t byte) { USART6->TDR = byte; }
uint8_t rs485_port_read(void) { return (uint8_t)USART6->RDR; }
