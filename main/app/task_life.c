/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  task life: nhịp 500 ms, nuôi watchdog, LED RGB báo trạng thái (nếu đã biết chân)
 ******************************************************************************
**/

#include "task_life.h"

#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_task_wdt.h"

#include "app_fio.h"
#include "app_mqtt.h"
#include "app_net.h"
#include "io_cfg.h"
#include "led_rgb.h"

static const char* TAG = "task_life";

#define TASK_LIFE_PERIOD_MS             (500)
#define LED_LEVEL                       (12)        /* độ sáng thấp, đủ nhìn */

/*
 * LED (docs/ARCHITECTURE.md mục 7.7), nháy 1 Hz:
 *   đỏ      có điểm lỗi (AI ngoài dải / COMM_ERROR, DO đang khóa lỗi)
 *   xanh lá đã nối broker
 *   vàng    chưa có mạng hoặc chưa nối broker
 * LED_RGB_IO_PIN = GPIO_NUM_NC (chưa dò bằng lệnh `led`) thì bỏ qua.
 */
static void led_show(bool on) {
    uint8_t r = 0, g = 0;
    if (app_fio_any_fault()) {
        r = LED_LEVEL;
    }
    else if (app_mqtt_connected()) {
        g = LED_LEVEL;
    }
    else {
        r = LED_LEVEL;
        g = LED_LEVEL;
    }
    led_rgb_set(on ? r : 0, on ? g : 0, 0);
}

void task_life_handler(void* argv) {
    (void)argv;

    /* task này treo quá CONFIG_ESP_TASK_WDT_TIMEOUT_S thì chip reset */
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    bool led_ok = false;
    if (LED_RGB_IO_PIN != GPIO_NUM_NC) {
        led_ok = (led_rgb_init(LED_RGB_IO_PIN) == ESP_OK);
        if (!led_ok) {
            ESP_LOGW(TAG, "LED RGB GPIO%d không mở được", LED_RGB_IO_PIN);
        }
    }

    bool on = false;
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(TASK_LIFE_PERIOD_MS));

        esp_task_wdt_reset();

        if (led_ok) {
            on = !on;
            led_show(on);
        }
    }
}
