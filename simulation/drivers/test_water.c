#include <assert.h>
#include "device_port.h"
#include "bsp_water.h"
static unsigned adc, calls;
DeviceStatus port_adc_sample(uint16_t *value)
{
    ++calls;
    if (adc > 65535) return DEV_TIMEOUT;
    *value = adc;
    return DEV_OK;
}
int main(void)
{
    WaterSample s = {0};
    assert(BSP_Water_Read(&s)==DEV_OK && !s.wet && !s.millivolts && calls==8);
    adc=65535;
    assert(BSP_Water_Read(&s)==DEV_OK && s.wet && s.millivolts==3300);
    adc=19859;
    assert(BSP_Water_Read(&s)==DEV_OK && s.wet && s.millivolts==1000);
    adc=65536;
    assert(BSP_Water_Read(&s)==DEV_TIMEOUT && s.millivolts==1000);
    adc=100;
    assert(BSP_Water_Read(&s)==DEV_OK && !s.wet);
    adc=19859;
    assert(BSP_Water_Read(&s)==DEV_OK && !s.wet);
}
