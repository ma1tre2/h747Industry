#pragma once
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { HEARTBEAT_CAPACITY = 56 };
typedef struct {
    uint32_t tick;
    uint32_t beat;
    bool running;
} Heartbeat;

void heartbeat_encode(char out[HEARTBEAT_CAPACITY], Heartbeat value);
bool heartbeat_decode(const char *line, Heartbeat *result);

#ifdef __cplusplus
}
#endif
