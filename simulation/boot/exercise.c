#include "main.h"
#include "handoff.h"
#include "health.h"
#ifdef CORE_CM7
#include "usart.h"
#include <string.h>
#endif

/* Only linked into the reset fixture. No control mailbox in hardware builds. */
void exercise_app(void)
{
    volatile uint32_t *control=(volatile uint32_t *)USER_START;
#ifdef CORE_CM4
    if (control[0]==3) for (;;) __WFI();
#else
    MX_USART1_UART_Init();
#endif
    app_ready(true);
#ifdef CORE_CM7
    const char *result=handoff.status7!=2 ? "BOOT timeout\r\n" :
        handoff.selected.slot==SLOT_A ? "BOOT A CM7+CM4 RPMsg OK\r\n" : "BOOT B CM7+CM4 RPMsg OK\r\n";
    HAL_UART_Transmit(&huart1,(const uint8_t *)result,strlen(result),50);
    if (control[0]==1 || control[0]==2)
        control[1]=app_request_trial(control[0]-1,BOOT_TRIES) ? 1 : 2;
#endif
    for (;;) __WFI();
}
