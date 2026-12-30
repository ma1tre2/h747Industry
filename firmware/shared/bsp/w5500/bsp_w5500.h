#pragma once
#include "device_status.h"
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t gateway[4], mask[4], mac[6], ip[4];
} WizNetwork;

/* One TCP client on socket 0, owned by one task. No automatic network traffic. */
DeviceStatus BSP_W5500_Init(const WizNetwork *network);
DeviceStatus BSP_W5500_Link(bool *up);
DeviceStatus BSP_W5500_Connect(uint16_t local, const uint8_t remote[4], uint16_t port);
DeviceStatus BSP_W5500_Send(const uint8_t *data, uint16_t size);
DeviceStatus BSP_W5500_Receive(uint8_t *out, uint16_t capacity, uint16_t *count);
DeviceStatus BSP_W5500_Close(void);
