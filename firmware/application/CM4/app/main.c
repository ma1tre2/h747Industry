#include "board.h"

/* CM7 owns LD1 and USART1. Peripheral handoff and IPC are pending. */
int main(void)
{
    for (;;) board_idle();
}
