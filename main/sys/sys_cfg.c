/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  tiện ích hệ thống: NVS, lý do reset, heap, reset
 ******************************************************************************
**/

#include "sys_cfg.h"

#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "nvs_flash.h"

static const char* TAG = "sys_cfg";

esp_err_t sys_nvs_init(void) {
    esp_err_t err = nvs_flash_init();

    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS hỏng hoặc khác phiên bản, xóa và khởi tạo lại");
        err = nvs_flash_erase();
        if (err == ESP_OK) {
            err = nvs_flash_init();
        }
    }

    return err;
}

const char* sys_reset_reason_str(void) {
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "POWERON";
    case ESP_RST_EXT:       return "EXT";
    case ESP_RST_SW:        return "SW";
    case ESP_RST_PANIC:     return "PANIC";
    case ESP_RST_INT_WDT:   return "INT_WDT";
    case ESP_RST_TASK_WDT:  return "TASK_WDT";
    case ESP_RST_WDT:       return "WDT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    case ESP_RST_BROWNOUT:  return "BROWNOUT";
    case ESP_RST_SDIO:      return "SDIO";
    case ESP_RST_USB:       return "USB";
    case ESP_RST_JTAG:      return "JTAG";
    default:                return "UNKNOWN";
    }
}

int64_t sys_uptime_ms(void) {
    return esp_timer_get_time() / 1000;
}

void sys_heap_info(uint32_t* free_size, uint32_t* min_free_size) {
    *free_size = heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
    *min_free_size = heap_caps_get_minimum_free_size(MALLOC_CAP_DEFAULT);
}

void sys_ctrl_reset(uint32_t delay_ms) {
    printf("reboot...\n");
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(delay_ms));
    esp_restart();
}
