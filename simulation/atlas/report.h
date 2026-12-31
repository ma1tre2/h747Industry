#pragma once

#ifdef CORE_CM4
#include "bsp_climate.h"
#include "bsp_water.h"
void atlas_publish(DeviceStatus climate_status, ClimateSample climate,
                   DeviceStatus water_status, WaterSample water);
#else
#include "bsp_touch.h"
void atlas_report_sample(void);
void atlas_report_touch(TouchPoint point);
#endif
