/* Shared by the standalone bring-up and slot applications. */
#include "device_port.h"
#include "bsp_climate.h"
#include "bsp_water.h"
#include "bsp_rs485.h"
#ifdef SLOT_APP
#include "health.h"
#endif
#ifdef CHIPVERSE_ATLAS
#include "report.h"
#endif

volatile DeviceStatus climate_status=DEV_NOT_READY, water_status=DEV_NOT_READY;
volatile WaterSample water_sample;
volatile ClimateSample climate_sample;
volatile uint8_t modbus_exception;

void industry_run(void)
{
    WaterSample water={0};
    ClimateSample climate={0};
    uint8_t exception;
    bool ready=BSP_RS485_Init()==RS485_OK;
#ifdef SLOT_APP
    app_ready(ready && BSP_Water_Read(&water)==DEV_OK);
#endif
    for (;;) {
        water_status=BSP_Water_Read(&water);
        if (water_status==DEV_OK) water_sample=water;
        if (ready) {
            climate_status=BSP_Climate_Read(&climate,&exception);
            modbus_exception=exception;
            if (climate_status==DEV_OK) climate_sample=climate;
        } else {
            ready=BSP_RS485_Init()==RS485_OK;
        }
#ifdef CHIPVERSE_ATLAS
        atlas_publish(climate_status, climate, water_status, water);
#endif
        port_wait_ms(1000);
    }
}
