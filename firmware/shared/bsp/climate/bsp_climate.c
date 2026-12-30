#include "bsp_climate.h"
#include "bsp_climate_conf.h"
#include "bsp_rs485.h"
#include "bsp_rs485_conf.h"
#include "modbus_rtu.h"
#include "rs485_port.h"

static DeviceStatus translate(RS485_Status status)
{
    switch (status) {
    case RS485_TIMEOUT: return DEV_TIMEOUT;
    case RS485_BUSY: return DEV_BUSY;
    case RS485_NOT_READY: return DEV_NOT_READY;
    default: return DEV_IO;
    }
}

DeviceStatus BSP_Climate_Read(ClimateSample *out, uint8_t *exception)
{
    uint8_t tx[8], rx[9];
    uint16_t words[2];
    size_t n;
    if (exception) *exception = 0;
    if (!out || rtu_read_inputs(CLIMATE_UNIT, CLIMATE_START, 2, tx) != RTU_OK)
        return DEV_INVALID;
    RS485_Status rc = BSP_RS485_Send(tx, sizeof tx, RS485_TX_TIMEOUT_MS);
    if (rc != RS485_OK) return translate(rc);
    uint32_t start = rs485_port_ms();
    rc = BSP_RS485_Receive(rx, 3, &n, CLIMATE_TIMEOUT_MS);
    if (rc != RS485_OK) return translate(rc);
    if (rx[0] != CLIMATE_UNIT || !((rx[1] == 4 && rx[2] == 4) || rx[1] == 0x84))
        return DEV_PROTOCOL;
    size_t size = rx[1] == 4 ? 9 : 5;
    uint32_t elapsed = rs485_port_ms() - start;
    if (elapsed >= CLIMATE_TIMEOUT_MS) return DEV_TIMEOUT;
    rc = BSP_RS485_Receive(rx + 3, size - 3, &n, CLIMATE_TIMEOUT_MS - elapsed);
    if (rc != RS485_OK) return translate(rc);
    switch (rtu_parse_inputs(CLIMATE_UNIT, rx, size, words, 2, exception)) {
    case RTU_EXCEPTION: return DEV_EXCEPTION;
    case RTU_BAD_CRC: return DEV_CRC;
    case RTU_OK: break;
    default: return DEV_PROTOCOL;
    }
    int t = words[0];
    if (t > CLIMATE_NEGATIVE_BASE) t = CLIMATE_NEGATIVE_BASE - t;
    if (t < CLIMATE_MIN_TENTHS || t > CLIMATE_MAX_TENTHS || words[1] > 1000)
        return DEV_RANGE;
    *out = (ClimateSample){(int16_t)t, words[1]};
    return DEV_OK;
}
