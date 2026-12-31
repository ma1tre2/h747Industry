#pragma once
#include "layout.h"
#include <stdbool.h>
#define BOOT_TRIES 3u

typedef struct {
    uint32_t slot, release, sequence, trial;
} Selection;

/* EEPROM v1, little endian. Last page contains the commit marker only. */
typedef struct {
    uint32_t magic, schema, sequence, confirmed, pending, attempts;
    uint32_t confirmed_id, pending_id, reserved[3], crc;
    uint32_t commit, padding[3];
} BootRecord;

bool boot_select(Selection *out);
bool boot_request(const Selection *running, unsigned target, unsigned attempts);
bool boot_confirm(const Selection *running);
