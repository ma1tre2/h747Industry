#include "heartbeat.h"
#include <string.h>

static char *append_number(char *dst, uint32_t value)
{
    char digits[10];
    unsigned n = 0;
    do {
        digits[n++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value);
    while (n) *dst++ = digits[--n];
    return dst;
}

#define PREFIX "[CM7] tick="
#define SEPARATOR " beat="
_Static_assert(sizeof(PREFIX "4294967295" SEPARATOR "4294967295 STALLED\r\n") <=
               HEARTBEAT_CAPACITY, "heartbeat buffer too small");

void heartbeat_encode(char out[HEARTBEAT_CAPACITY], Heartbeat value)
{
    strcpy(out, PREFIX);
    char *p = append_number(out + sizeof(PREFIX) - 1U, value.tick);
    strcpy(p, SEPARATOR);
    p = append_number(p + sizeof(SEPARATOR) - 1U, value.beat);
    strcpy(p, value.running ? " RUN\r\n" : " STALLED\r\n");
}

static bool parse_number(const char **src, uint32_t *value)
{
    const char *p = *src;
    uint32_t n = 0;
    while (*p >= '0' && *p <= '9') {
        uint32_t digit = (uint32_t)(*p++ - '0');
        if (n > (UINT32_MAX - digit) / 10U) return false;
        n = n * 10U + digit;
    }
    if (p == *src) return false;
    *value = n;
    *src = p;
    return true;
}

bool heartbeat_decode(const char *line, Heartbeat *result)
{
    Heartbeat frame;
    if (!line || !result || strncmp(line, PREFIX, sizeof(PREFIX) - 1U)) return false;
    line += sizeof(PREFIX) - 1U;
    if (!parse_number(&line, &frame.tick) ||
        strncmp(line, SEPARATOR, sizeof(SEPARATOR) - 1U)) return false;
    line += sizeof(SEPARATOR) - 1U;
    if (!parse_number(&line, &frame.beat)) return false;
    if (!strncmp(line, " RUN", 4)) {
        frame.running = true;
        line += 4;
    } else if (!strncmp(line, " STALLED", 8)) {
        frame.running = false;
        line += 8;
    } else return false;
    if (*line && strcmp(line, "\r\n") && strcmp(line, "\n")) return false;
    *result = frame;
    return true;
}
