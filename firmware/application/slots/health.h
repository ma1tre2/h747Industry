#pragma once
#include "boot.h"
bool health_exchange(const Selection *s);
void app_ready(bool healthy);
#ifdef CORE_CM7
/* After programming and verifying an inactive pair, request a trial then reset. */
bool app_request_trial(unsigned slot, unsigned attempts);
#endif
