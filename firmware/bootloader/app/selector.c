#include "main.h"
#include "handoff.h"
#include "i2c.h"

static void await_stub(unsigned expected)
{
    uint32_t start=HAL_GetTick();
    while (handoff.response!=expected) {
        if (handoff.response==REJECT || HAL_GetTick()-start>=3000) {
            handoff.status7=0xe2;
            Error_Handler();
        }
    }
    __DMB();
}

int main(void)
{
    handoff.command=IDLE;
    __DMB();
    handoff.response=0;
    handoff.host_up=handoff.exchanges=0;
    handoff.status4=handoff.status7=0;
    platform_init();
    Selection s;
    if (!boot_select(&s)) {
        handoff.status7=0xe1;
        Error_Handler();
    }
    await_stub(READY);
    handoff.selected=s;
    __DMB();
    handoff.command=CHECK;
    await_stub(ACCEPT);
    if (HAL_I2C_DeInit(&hi2c4)!=HAL_OK) Error_Handler();
    __DMB();
    handoff.command=GO;
    __DSB();
    jump_to(slot_base(7,s.slot));
}
