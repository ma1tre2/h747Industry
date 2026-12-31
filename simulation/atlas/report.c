#include "report.h"
#include "main.h"
#include <stdint.h>

typedef struct {
    uint32_t sequence;
    uint32_t climate_status;
    int32_t temperature_x10;
    uint32_t humidity_x10;
    uint32_t water_status;
    uint32_t millivolts;
    uint32_t wet;
} AtlasSample;

/* The direct simulation images leave the final cache line of SRAM4 free.
   CM4 is the only writer. CM7 uses uncached reads in this build. */
static volatile AtlasSample *const sample = (volatile AtlasSample *)0x3800ffe0UL;

#ifdef CORE_CM4
void atlas_publish(DeviceStatus climate_status, ClimateSample climate,
                   DeviceStatus water_status, WaterSample water)
{
    static uint32_t sequence;
    sample->sequence = sequence + 1U;
    __DMB();
    sample->climate_status = climate_status;
    sample->temperature_x10 = climate.temperature_x10;
    sample->humidity_x10 = climate.humidity_x10;
    sample->water_status = water_status;
    sample->millivolts = water.millivolts;
    sample->wet = water.wet;
    __DMB();
    sequence += 2U;
    if (!sequence) sequence = 2U;
    sample->sequence = sequence;
}
#else
#include "usart.h"
#include <string.h>

static void serial(const char *line)
{
    HAL_UART_Transmit(&huart1, (const uint8_t *)line, (uint16_t)strlen(line), 50);
}

static void number(uint32_t value)
{
    char digits[11];
    char *p = digits + sizeof digits - 1;
    *p = '\0';
    do {
        *--p = '0' + value % 10U;
        value /= 10U;
    } while (value);
    serial(p);
}

static void field(const char *name, uint32_t value)
{
    serial(name);
    number(value);
}

void atlas_report_sample(void)
{
    static AtlasSample last;
    uint32_t sequence = sample->sequence;
    if (!sequence || sequence == last.sequence || (sequence & 1U)) return;
    __DMB();
    AtlasSample data = *sample;
    __DMB();
    if (sequence != data.sequence || sequence != sample->sequence) return;
    if (!last.sequence || data.climate_status != last.climate_status ||
        data.temperature_x10 != last.temperature_x10 || data.humidity_x10 != last.humidity_x10 ||
        data.water_status != last.water_status || data.millivolts != last.millivolts ||
        data.wet != last.wet) {
        serial("[CM4] temp_x10=");
        if (data.temperature_x10 < 0) serial("-");
        number(data.temperature_x10 < 0 ? 0U - (uint32_t)data.temperature_x10 :
                                          (uint32_t)data.temperature_x10);
        field(" rh_x10=", data.humidity_x10);
        field(" water=", data.millivolts);
        field(" mV wet=", data.wet);
        field(" climate_rc=", data.climate_status);
        field(" adc_rc=", data.water_status);
        serial("\r\n");
    }
    last = data;
}

void atlas_report_touch(TouchPoint point)
{
    static TouchPoint last;
    if (point.pressed == last.pressed && point.x == last.x && point.y == last.y) return;
    if (point.pressed) {
        field("[TOUCH] down x=", point.x);
        field(" y=", point.y);
        serial("\r\n");
    } else {
        serial("[TOUCH] up\r\n");
    }
    last = point;
}
#endif
