#include "modbus_rtu.h"

uint16_t rtu_crc(const uint8_t *data, size_t n)
{
    uint16_t crc = 0xffff;
    while (n--) {
        crc ^= *data++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xa001U : 0U);
    }
    return crc;
}

RtuResult rtu_read_inputs(uint8_t unit, uint16_t start, uint16_t count, uint8_t out[8])
{
    if (!out || !unit || unit > 247 || !count || count > 125 ||
        (uint32_t)start + count > 65536U) return RTU_INVALID;
    out[0] = unit;
    out[1] = 4;
    out[2] = start >> 8;
    out[3] = (uint8_t)start;
    out[4] = count >> 8;
    out[5] = (uint8_t)count;
    uint16_t crc = rtu_crc(out, 6);
    out[6] = (uint8_t)crc;
    out[7] = crc >> 8;
    return RTU_OK;
}

RtuResult rtu_parse_inputs(uint8_t unit, const uint8_t *frame, size_t size,
                           uint16_t *words, uint16_t count, uint8_t *exception)
{
    if (exception) *exception = 0;
    if (!unit || unit > 247 || !frame || !words || !count || count > 125 ||
        size < 5 || size > 255 || frame[0] != unit) return RTU_INVALID;
    if (rtu_crc(frame, size)) return RTU_BAD_CRC;
    if (frame[1] == 0x84 && size == 5 && frame[2]) {
        if (exception) *exception = frame[2];
        return RTU_EXCEPTION;
    }
    if (frame[1] != 4 || frame[2] != 2U * count || size != 5U + 2U * count)
        return RTU_INVALID;
    for (unsigned i = 0; i < count; ++i)
        words[i] = ((uint16_t)frame[3+2*i] << 8) | frame[4+2*i];
    return RTU_OK;
}
