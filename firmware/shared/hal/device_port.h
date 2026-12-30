#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "device_status.h"

DeviceStatus port_adc_sample(uint16_t *value);

void port_wiz_reset(void);
DeviceStatus port_wiz_transfer(uint8_t block, uint16_t offset, const uint8_t *tx,
                               uint8_t *rx, uint16_t size);
void port_wait_ms(uint32_t ms);
void port_report(const char *name,DeviceStatus rc);

DeviceStatus port_ee_access(uint8_t address, uint8_t offset, const uint8_t *tx,
                            uint8_t *rx, uint16_t size);
DeviceStatus port_ee_ready(uint8_t address);

DeviceStatus port_sd_info(uint32_t *sectors);
DeviceStatus port_sd_io(bool write, uint32_t sector, uint8_t *buffer, uint32_t timeout);
void port_cache_sync(void *buffer, size_t bytes, bool invalidate);

typedef enum { RAM_CLOCK, RAM_PRECHARGE, RAM_REFRESH, RAM_MODE } RamCommand;
DeviceStatus port_ram_command(RamCommand cmd, unsigned argument);
DeviceStatus port_ram_refresh(unsigned count);
DeviceStatus port_display_start(void);
void port_display_backlight(bool on);

void port_touch_reset(uint8_t address);
DeviceStatus port_touch_io(uint8_t address, uint16_t reg, const uint8_t *tx,
                           uint8_t *rx, uint16_t size);
