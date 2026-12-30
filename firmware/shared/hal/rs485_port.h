#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { PORT_TX_READY = 1, PORT_TC = 2, PORT_RX_READY = 4, PORT_ERROR = 8 };
bool rs485_port_init(void);
uint32_t rs485_port_ms(void);
void rs485_port_de(bool high);
void rs485_port_nre(bool high);
uint32_t rs485_port_status(void);
void rs485_port_clear(void);
void rs485_port_write(uint8_t byte);
uint8_t rs485_port_read(void);
