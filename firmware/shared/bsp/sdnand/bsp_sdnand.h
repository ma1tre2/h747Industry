#pragma once
#include <stdint.h>
#include "device_status.h"

/* Single storage owner. One logical block is always 512 bytes. */
DeviceStatus BSP_SD_Init(uint32_t *sectors);
DeviceStatus BSP_SD_Read(uint32_t first, uint32_t count, void *buffer);
DeviceStatus BSP_SD_Write(uint32_t first, uint32_t count, const void *buffer);
