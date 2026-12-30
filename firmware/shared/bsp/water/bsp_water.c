#include "bsp_water.h"
#include "bsp_water_conf.h"
#include "device_port.h"

_Static_assert(WATER_DRY_MV < WATER_WET_MV && WATER_WET_MV <= WATER_VREF_MV, "water thresholds");
_Static_assert(WATER_SAMPLES && WATER_SAMPLES <= 256, "water samples");

DeviceStatus BSP_Water_Read(WaterSample *sample)
{
    if (!sample) return DEV_INVALID;
    uint32_t sum = 0;
    for (unsigned i = 0; i < WATER_SAMPLES; ++i) {
        uint16_t value;
        DeviceStatus rc = port_adc_sample(&value);
        if (rc != DEV_OK) return rc;
        sum += value;
    }
    uint16_t raw = (sum + WATER_SAMPLES/2U) / WATER_SAMPLES;
    uint16_t mv = ((uint32_t)raw * WATER_VREF_MV + 32767U) / 65535U;
    bool wet = sample->wet ? mv > WATER_DRY_MV : mv >= WATER_WET_MV;
    *sample = (WaterSample){raw, mv, wet};
    return DEV_OK;
}
