#pragma once
#include <stdbool.h>
#include <stdint.h>

void hal_idle(void);
void hal_disable_interrupts(void);
void hal_gpio_i_output(unsigned pin, bool high);
void hal_gpio_i_write(unsigned pin, bool high);
void hal_usart1_init(uint32_t baud);
bool hal_usart1_tx(uint8_t byte);
