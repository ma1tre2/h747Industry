#pragma once
#include "boot.h"

enum { IDLE, CHECK, GO, READY=0x7474, ACCEPT, REJECT };
typedef struct {
    uint32_t command, response;
    Selection selected;
    uint32_t host_up, status7, status4, exchanges;
} Handoff;
_Static_assert(sizeof(Handoff)<=USER_START-HANDOFF_START, "handoff overflow");
extern volatile Handoff handoff;
void jump_to(uint32_t base) __attribute__((noreturn));
void platform_init(void);
void Error_Handler(void) __attribute__((noreturn));
