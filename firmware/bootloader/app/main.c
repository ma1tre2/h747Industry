#include "board.h"

/* Standalone bring-up only. Never branch to an unverified application. */
int main(void)
{
    board_init();
    board_write("[BL] h747Industry CM7 HOLD\r\n");
    for (;;) board_idle();
}
