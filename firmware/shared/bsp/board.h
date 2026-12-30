#pragma once
#include <stdbool.h>

void board_idle(void);
#ifdef CORE_CM7
void board_init(void);
void board_led(bool on);
void board_write(const char *text);
void board_panic(const char *reason) __attribute__((noreturn));
#endif
