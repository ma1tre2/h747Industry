#pragma once
#include "device_status.h"
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    uint16_t raw;
    uint16_t millivolts;
    bool wet;
} WaterSample;
/* Zero initialize once. Preserve the previous sample for hysteresis. */
DeviceStatus BSP_Water_Read(WaterSample *sample);
