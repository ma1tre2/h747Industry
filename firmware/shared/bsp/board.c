#include "board.h"
#include "platform.h"

void board_idle(void) { hal_idle(); }

#ifdef CORE_CM7
enum { LED1_PIN = 12 };

void board_led(bool on)
{
    hal_gpio_i_write(LED1_PIN, !on); /* DISCO LD1 is active low. */
}

void board_init(void)
{
    hal_gpio_i_output(LED1_PIN, true);
    hal_usart1_init(115200U);
}

void board_write(const char *text)
{
    while (*text && hal_usart1_tx((uint8_t)*text)) ++text;
}

void board_panic(const char *reason)
{
    hal_disable_interrupts();
    board_led(true);
    board_write("[FAULT] ");
    board_write(reason);
    board_write("\r\n");
    for (;;) board_idle();
}

void HardFault_Handler(void) { board_panic("HardFault"); }
#endif
