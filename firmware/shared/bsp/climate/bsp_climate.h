#pragma once
#include <stdint.h>
#include "device_status.h"
typedef struct {
    int16_t temperature_x10;
    uint16_t humidity_x10;
} ClimateSample;
/* Call after BSP_RS485_Init. One owner, leave at least 3.5 character times between frames. */
DeviceStatus BSP_Climate_Read(ClimateSample *out, uint8_t *exception);
