/* Diagnostic image only: forward CM4 test data from SRAM4 to ChipVerse UART. */
#include "board.h"
#include <stdint.h>
#include "stm32h7xx.h"

static volatile uint32_t remaining_ms = 3000;
void SysTick_Handler(void)
{
    if (remaining_ms) --remaining_ms;
}

static void put_number(uint32_t n)
{
    char s[11];
    char *p = s + 10;
    *p = 0;
    do {
        *--p = '0' + n % 10;
        n /= 10;
    } while (n);
    board_write(p);
}

int main(void)
{
    const volatile uint32_t *report = (const volatile uint32_t *)0x38000000UL;
    board_init();
    SysTick_Config(400000U);
    board_write("[CM7] waiting for CM4 MAX485 test\r\n");
    while (report[0] != 0x48500002U) {
        if (!remaining_ms) board_panic("CM4 test did not finish");
        if (report[0] == 0x48500001U) board_led(true);
        board_idle();
    }
    __DMB();
    board_led(false);
    board_write("[CM4] station 1 (3 requests): ");
    for (int i = 1; i <= 3; i++) {
        put_number(report[i]);
        board_write(" ");
    }
    board_write("middle_ms=");
    put_number(report[4]);
    board_write(" (1=valid, 23=RX timeout)\r\n");
    for (;;) board_idle();
}
