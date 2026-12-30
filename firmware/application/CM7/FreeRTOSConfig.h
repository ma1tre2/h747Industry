#pragma once
#include <stdint.h>

/* ChipVerse h747-cm7 uses the Renode stm32h747.repl SysTick clock. */
#define configCPU_CLOCK_HZ                      400000000UL
#define configTICK_RATE_HZ                       1000U
#define configUSE_PREEMPTION                     1
#define configUSE_16_BIT_TICKS                   0
#define configMAX_PRIORITIES                     5
#define configMINIMAL_STACK_SIZE                 128U
#define configTOTAL_HEAP_SIZE                    (16U * 1024U)
#define configMAX_TASK_NAME_LEN                  16
#define configUSE_IDLE_HOOK                      1
#define configUSE_TICK_HOOK                      0
#define configUSE_TIMERS                         0
#define configCHECK_FOR_STACK_OVERFLOW           2
#define configUSE_MALLOC_FAILED_HOOK             1
#define INCLUDE_xTaskDelayUntil                  1
#define configPRIO_BITS                          4
#define configKERNEL_INTERRUPT_PRIORITY          (15U << (8U - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY     (5U << (8U - configPRIO_BITS))
#define vPortSVCHandler                          SVC_Handler
#define xPortPendSVHandler                       PendSV_Handler
#define xPortSysTickHandler                      SysTick_Handler

void board_panic(const char *reason) __attribute__((noreturn));
#define configASSERT(condition) do { if (!(condition)) board_panic("assert: " #condition); } while (0)
