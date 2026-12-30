#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
    RS485_OK, RS485_INVALID, RS485_BUSY, RS485_TIMEOUT,
    RS485_UART_ERROR, RS485_NOT_READY
} RS485_Status;

/* Single owner, polling. Serialize whole request/response pairs in the caller.
 * Timeouts bound the entire call, in milliseconds. Buffers belong to caller. */
RS485_Status BSP_RS485_Init(void);
RS485_Status BSP_RS485_Send(const uint8_t *data, size_t length, uint32_t timeout_ms);
/* Read exactly length bytes. A timeout may leave a partial count in received. */
RS485_Status BSP_RS485_Receive(uint8_t *data, size_t length, size_t *received,
                               uint32_t timeout_ms);
