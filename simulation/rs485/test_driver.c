/* Compile on the host with bsp_rs485.c instead of the MCU port. */
#include "bsp_rs485.h"
#include "bsp_rs485_conf.h"
#include "rs485_port.h"
#include <assert.h>
#include <stdio.h>

static bool init_ok, de, nre, freeze_tick, fault, stall_tc, stall_tx, tc;
static uint32_t now;
static unsigned polls, count, pending, cleared;
static uint8_t message[] = {0x55, 0xaa};

bool rs485_port_init(void) { return init_ok; }
uint32_t rs485_port_ms(void) { return now; }

void rs485_port_nre(bool high)
{
    if (high) assert(!de && !nre);
    if (!high && de && !stall_tc && !stall_tx && !fault) assert(tc);
    nre = high;
}

void rs485_port_de(bool high)
{
    assert(nre == high);
    if (high) {
        tc = false;
        polls = count = 0;
    }
    de = high;
}

uint32_t rs485_port_status(void)
{
    if (!freeze_tick) ++now;
    if (fault) return PORT_ERROR;
    if (!de) return pending ? PORT_RX_READY : 0;
    if (stall_tx) return 0;
    if (count == sizeof message && !stall_tc && ++polls == 3) tc = true;
    return PORT_TX_READY | (tc ? PORT_TC : 0);
}

void rs485_port_clear(void)
{
    ++cleared;
    pending = 0;
}

void rs485_port_write(uint8_t byte)
{
    assert(de && nre && count < sizeof message && message[count] == byte);
    ++count;
    assert(BSP_RS485_Send(message, sizeof message, 1) == RS485_BUSY);
}

uint8_t rs485_port_read(void)
{
    assert(!de && !nre && pending);
    return (uint8_t)pending--;
}

static void send_expect(RS485_Status result)
{
    assert(BSP_RS485_Send(message, sizeof message, 10) == result);
    assert(!de && !nre);
}

int main(void)
{
    size_t n;
    uint8_t rx[2];
    assert(BSP_RS485_Init() == RS485_UART_ERROR);
    send_expect(RS485_NOT_READY);
    assert(BSP_RS485_Receive(rx, 2, &n, 5) == RS485_NOT_READY && !n);
    init_ok = true;
    assert(BSP_RS485_Init() == RS485_OK);
    assert(BSP_RS485_Send(NULL, 1, 5) == RS485_INVALID);
    assert(BSP_RS485_Send(message, RS485_TX_CAPACITY + 1, 5) == RS485_INVALID);
    assert(BSP_RS485_Receive(rx, 2, NULL, 5) == RS485_INVALID);
    assert(BSP_RS485_Receive(rx, 2, &n, 0) == RS485_INVALID && !n);
    now = UINT32_MAX - 2;
    send_expect(RS485_OK);
    assert(now == 2 && polls == 3 && tc);
    stall_tc = true;
    send_expect(RS485_TIMEOUT);
    assert(!tc && count == 2 && now == 12);
    stall_tc = false;
    stall_tx = true;
    freeze_tick = true;
    send_expect(RS485_TIMEOUT);
    assert(!count && now == 12);
    freeze_tick = stall_tx = false;
    fault = true;
    send_expect(RS485_UART_ERROR);
    unsigned before = cleared;
    assert(BSP_RS485_Receive(rx, 2, &n, 10) == RS485_UART_ERROR && !n);
    assert(cleared == before + 1);
    fault = false;
    pending = 1;
    now = UINT32_MAX - 1;
    assert(BSP_RS485_Receive(rx, 2, &n, 4) == RS485_TIMEOUT);
    assert(n == 1 && rx[0] == 1 && now == 2 && !de && !nre);
    send_expect(RS485_OK);
    pending = 2;
    assert(BSP_RS485_Receive(rx, 2, &n, 10) == RS485_OK);
    assert(n == 2 && rx[0] == 2 && rx[1] == 1);
    puts("PASS: direction, TC, timeout, stalled tick, wrap, busy, UART error, partial RX, recovery");
}
