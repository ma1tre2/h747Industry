/* Standalone link test only. No sensor service or application register map. */
#include "bsp_rs485.h"
#include "bsp_rs485_conf.h"
#include "rs485_port.h"
#include "board.h"

#ifdef CHIPVERSE_DUAL_TEST
#include "stm32h7xx.h"
#define probe_result ((volatile uint32_t *)0x38000000UL)
#else
volatile uint32_t probe_result[8];
#endif
static uint8_t tx[RS485_TX_CAPACITY] = {1, 4, 0, 0, 0, 2};
static uint8_t rx[RS485_RX_CAPACITY];

static uint16_t crc16(const uint8_t *p, size_t n)
{
    uint16_t crc = 0xffff;
    while (n--) {
        crc ^= *p++;
        for (unsigned i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xa001U : 0U);
    }
    return crc;
}

static uint32_t query(uint8_t station)
{
    tx[0] = station;
    uint16_t crc = crc16(tx, 6);
    tx[6] = (uint8_t)crc;
    tx[7] = (uint8_t)(crc >> 8);
    RS485_Status status = BSP_RS485_Send(tx, 8, RS485_TX_TIMEOUT_MS);
    if (status != RS485_OK) return 10U + status;
    size_t n;
    status = BSP_RS485_Receive(rx, 9, &n, RS485_RX_TIMEOUT_MS);
    if (status != RS485_OK) return n ? 30U + status : 20U + status;
    if (n != 9 || rx[0] != station || rx[1] != 4 || rx[2] != 4 ||
        crc16(rx, n) != 0) return 40;
    probe_result[5] = ((uint32_t)rx[3] << 8) | rx[4];
    probe_result[6] = ((uint32_t)rx[5] << 8) | rx[6];
    return 1;
}

static void gap(void)
{
    uint32_t start = rs485_port_ms();
    while ((uint32_t)(rs485_port_ms() - start) < 5U) board_idle();
}

int main(void)
{
    for (unsigned i = 0; i < 8; ++i) probe_result[i] = 0;
    probe_result[0] = 0x48500001;
    if (BSP_RS485_Init() == RS485_OK) {
        probe_result[1] = query(1);
        gap();
        uint32_t start = rs485_port_ms();
        probe_result[2] = query(1); /* Fixture opens the link for burst 2. */
        probe_result[4] = rs485_port_ms() - start;
        gap();
        probe_result[3] = query(1);
        probe_result[7] = rs485_port_ms();
#ifdef CHIPVERSE_DUAL_TEST
        __DMB();
#endif
        probe_result[0] = 0x48500002;
    }
    for (;;) board_idle();
}
