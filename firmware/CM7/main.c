#include "board.h"
#include "stm32h7xx.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

static QueueHandle_t latest_beat;

static void heartbeat_task(void *arg)
{
    (void)arg;
    TickType_t wake = xTaskGetTickCount();
    uint32_t count = 0;
    for (;;) {
        ++count;
        board_led((count & 1U) != 0U);
        xQueueOverwrite(latest_beat, &count);
        xTaskDelayUntil(&wake, pdMS_TO_TICKS(500));
    }
}

static void monitor_task(void *arg)
{
    (void)arg;
    TickType_t wake = xTaskGetTickCount();
    uint32_t previous = 0;
    for (;;) {
        uint32_t count = 0;
        xTaskDelayUntil(&wake, pdMS_TO_TICKS(1000));
        BaseType_t received = xQueueReceive(latest_beat, &count, 0);
        board_write("[CM7] tick=");
        board_write_u32(xTaskGetTickCount());
        board_write(" beat=");
        board_write_u32(received ? count : previous);
        board_write(received && count != previous ? " RUN\r\n" : " STALLED\r\n");
        if (received) previous = count;
    }
}

void vApplicationIdleHook(void) { __WFI(); }
void vApplicationMallocFailedHook(void) { board_panic("heap exhausted"); }
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    board_panic("stack overflow");
}

int main(void)
{
    board_init();
    board_write("[BOOT] h747Industry CM7 FreeRTOS " tskKERNEL_VERSION_NUMBER "\r\n");
    latest_beat = xQueueCreate(1, sizeof(uint32_t));
    if (!latest_beat ||
        xTaskCreate(heartbeat_task, "heartbeat", 256, NULL, 2, NULL) != pdPASS ||
        xTaskCreate(monitor_task, "monitor", 384, NULL, 1, NULL) != pdPASS)
        board_panic("task setup");
    vTaskStartScheduler();
    board_panic("scheduler returned");
}
