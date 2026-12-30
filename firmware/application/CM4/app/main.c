#include "board.h"

#include "bsp_rs485.h"

/* The normal application only listens. Test requests use the rs485 image. */
volatile RS485_Status cm4_rs485_status = RS485_NOT_READY;

int main(void)
{
    cm4_rs485_status = BSP_RS485_Init();
    for (;;) board_idle();
}
