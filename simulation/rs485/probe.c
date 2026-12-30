/* Sensor integration fixture. Never started by the production application. */
#include "bsp_climate.h"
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
static uint32_t query(void)
{
    ClimateSample sample;
    DeviceStatus rc = BSP_Climate_Read(&sample, NULL);
    if (rc == DEV_TIMEOUT) return 23;
    if (rc != DEV_OK) return 40 + rc;
    probe_result[5] = (uint32_t)(int32_t)sample.temperature_x10;
    probe_result[6] = sample.humidity_x10;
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
        probe_result[1] = query();
        gap();
        uint32_t start = rs485_port_ms();
        probe_result[2] = query(); /* Fixture opens the link for burst 2. */
        probe_result[4] = rs485_port_ms() - start;
        gap();
        probe_result[3] = query();
        probe_result[7] = rs485_port_ms();
#ifdef CHIPVERSE_DUAL_TEST
        __DMB();
#endif
        probe_result[0] = 0x48500002;
    }
    for (;;) board_idle();
}
