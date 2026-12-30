#pragma once
#include "device_status.h"
#include <stdint.h>
#include <stddef.h>
DeviceStatus BSP_EEPROM_Read(uint16_t offset, void *dst, size_t size);
/* Caller owns the selected range. Never use a boot record as a scratch area. */
DeviceStatus BSP_EEPROM_Write(uint16_t offset, const void *src, size_t size);
