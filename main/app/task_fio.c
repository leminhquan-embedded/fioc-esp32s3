/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  task fio: nhịp 10 ms quét DI / DO (FSM, failsafe) và một bước đọc AI (ADS1115)
 ******************************************************************************
**/

#include "task_fio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"

#include "app_fio.h"

#define FIO_TICK_MS                     (10)

static volatile uint32_t s_period_max_us = 0;
static volatile uint32_t s_busy_max_us = 0;
static volatile uint32_t s_overruns = 0;

void task_fio_stats(uint32_t* period_max_us, uint32_t* busy_max_us, uint32_t* overruns) {
    *period_max_us = s_period_max_us;
    *busy_max_us = s_busy_max_us;
    *overruns = s_overruns;
}

void task_fio_stats_reset(void) {
    s_period_max_us = 0;
    s_busy_max_us = 0;
    s_overruns = 0;
}

void task_fio_handler(void* argv) {
    (void)argv;

    /* task Field I/O treo thì chip reset; khi boot lại DO luôn OFF (docs/ARCHITECTURE.md mục 8) */
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    TickType_t last_wake = xTaskGetTickCount();
    int64_t prev_us = esp_timer_get_time();

    while (1) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(FIO_TICK_MS));

        int64_t t0 = esp_timer_get_time();
        uint32_t period = (uint32_t)(t0 - prev_us);
        prev_us = t0;
        if (period > s_period_max_us) {
            s_period_max_us = period;
        }
        if (period > (FIO_TICK_MS * 1000) * 3 / 2) {
            s_overruns++;
        }

        app_fio_io_scan();
        app_fio_ai_step();
        esp_task_wdt_reset();

        uint32_t busy = (uint32_t)(esp_timer_get_time() - t0);
        if (busy > s_busy_max_us) {
            s_busy_max_us = busy;
        }
    }
}
