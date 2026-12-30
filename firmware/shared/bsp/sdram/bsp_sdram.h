#pragma once
#include "device_status.h"
#include <stddef.h>
#include <stdint.h>
DeviceStatus BSP_SDRAM_Init(void);
/* Requires exclusive access before LTDC starts. Saves and restores sampled words. */
DeviceStatus BSP_SDRAM_Check(volatile uint32_t *base, size_t bytes);
