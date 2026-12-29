#pragma once
#include <stdbool.h>
#include <stdint.h>

void board_init(void);
void board_led(bool on);
void board_write(const char *text);
void board_write_u32(uint32_t value);
void board_panic(const char *reason) __attribute__((noreturn));
