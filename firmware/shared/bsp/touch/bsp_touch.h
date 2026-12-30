#pragma once
#include "device_status.h"
#include <stdint.h>
#include <stdbool.h>
typedef enum { TOUCH_NONE, TOUCH_GT911, TOUCH_FT5X06 } TouchType;
typedef struct { uint16_t x, y; bool pressed; } TouchPoint;
DeviceStatus BSP_Touch_Init(TouchType *type);
/* First contact. DEV_NOT_READY means no new sample, not a release. */
DeviceStatus BSP_Touch_Read(TouchPoint *point);
