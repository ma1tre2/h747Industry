#pragma once
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { RTU_OK, RTU_INVALID, RTU_BAD_CRC, RTU_EXCEPTION } RtuResult;
uint16_t rtu_crc(const uint8_t *data, size_t n);
RtuResult rtu_read_inputs(uint8_t unit, uint16_t start, uint16_t count, uint8_t out[8]);
RtuResult rtu_parse_inputs(uint8_t unit, const uint8_t *frame, size_t size,
                           uint16_t *words, uint16_t count, uint8_t *exception);
#ifdef __cplusplus
}
#endif
