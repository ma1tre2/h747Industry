#include "main.h"
#include "handoff.h"

int main(void)
{
    /* Discard even a retained GO. CM7 clears response before waiting for READY. */
    handoff.command=IDLE;
    __DMB();
    do {
        handoff.response=READY;
        __DMB();
    } while (handoff.command!=CHECK);
    __DMB();
    Selection s=handoff.selected;
    if (!s.release || image_release(4,s.slot)!=s.release) {
        handoff.response=REJECT;
        Error_Handler();
    }
    handoff.response=ACCEPT;
    __DMB();
    while (handoff.command!=GO) {}
    __DMB();
    jump_to(slot_base(4,s.slot));
}
