#include "bsp_rs485.h"
#include "bsp_rs485_conf.h"
#include "rs485_port.h"
#include <stdatomic.h>

static atomic_flag busy = ATOMIC_FLAG_INIT;
static bool ready;

static void listen(void)
{
    rs485_port_nre(false);
    rs485_port_de(false);
}

static RS485_Status unlock(RS485_Status rc)
{
    atomic_flag_clear(&busy);
    return rc;
}

RS485_Status BSP_RS485_Init(void)
{
    if (atomic_flag_test_and_set(&busy)) return RS485_BUSY;
    ready = rs485_port_init();
    listen();
    return unlock(ready ? RS485_OK : RS485_UART_ERROR);
}

static RS485_Status wait_flag(uint32_t mask, uint32_t start, uint32_t timeout)
{
    uint32_t previous = rs485_port_ms();
    uint32_t spins = 0;
    for (;;) {
        uint32_t flags = rs485_port_status();
        if (flags & PORT_ERROR) return RS485_UART_ERROR;
        uint32_t now = rs485_port_ms();
        if ((uint32_t)(now - start) >= timeout) return RS485_TIMEOUT;
        if (flags & mask) return RS485_OK;
        /* Fail closed if SysTick is masked or its clock has stopped. */
        if (previous != now) {
            previous = now;
            spins = 0;
        } else if (++spins > RS485_CORE_HZ / 100U) return RS485_TIMEOUT;
    }
}

RS485_Status BSP_RS485_Send(const uint8_t *data, size_t length, uint32_t timeout)
{
    if (!data || !length || length > RS485_TX_CAPACITY || !timeout ||
        timeout > INT32_MAX) return RS485_INVALID;
    if (atomic_flag_test_and_set(&busy)) return RS485_BUSY;
    if (!ready) return unlock(RS485_NOT_READY);

    uint32_t start = rs485_port_ms();
    rs485_port_nre(true);
    rs485_port_clear(); /* Discard stale input before a new request. */
    rs485_port_de(true);
    RS485_Status rc = RS485_OK;
    for (size_t i = 0; i < length; ++i) {
        rc = wait_flag(PORT_TX_READY, start, timeout);
        if (rc != RS485_OK) break;
        rs485_port_write(data[i]);
    }
    if (rc == RS485_OK) rc = wait_flag(PORT_TC, start, timeout);
    listen(); /* Never flush here: the peer may reply on the falling DE edge. */
    if (rc != RS485_OK) rs485_port_clear();
    return unlock(rc);
}

RS485_Status BSP_RS485_Receive(uint8_t *data, size_t length, size_t *received,
                               uint32_t timeout)
{
    if (!received) return RS485_INVALID;
    *received = 0;
    if (!data || !length || length > RS485_RX_CAPACITY || !timeout ||
        timeout > INT32_MAX) return RS485_INVALID;
    if (atomic_flag_test_and_set(&busy)) return RS485_BUSY;
    if (!ready) return unlock(RS485_NOT_READY);

    uint32_t start = rs485_port_ms();
    RS485_Status rc = RS485_OK;
    while (*received < length) {
        rc = wait_flag(PORT_RX_READY, start, timeout);
        if (rc != RS485_OK) {
            rs485_port_clear();
            break;
        }
        data[(*received)++] = rs485_port_read();
    }
    return unlock(rc);
}
