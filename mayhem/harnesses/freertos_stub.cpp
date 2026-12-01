// The ecophone sqlite VFS sleeps with FreeRTOS vTaskDelay; there is no scheduler in the harness.
#include <FreeRTOS.h>
#include <task.h>
extern "C" void vTaskDelay(const TickType_t) {}
