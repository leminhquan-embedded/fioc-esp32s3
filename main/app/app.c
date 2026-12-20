/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  app_main: thứ tự khởi động
 ******************************************************************************
**/

#include "app.h"

#include <stdio.h>

#include "esp_app_desc.h"
#include "esp_log.h"

#include "io_cfg.h"
#include "sys_cfg.h"
#include "rs485.h"
#include "app_net.h"
#include "app_cfg.h"
#include "app_fio.h"
#include "app_modbus.h"
#include "app_espnow.h"
#include "task_cloud.h"
#include "task_list.h"

static const char* TAG = "app";

void app_main(void) {
    /*************************************************************************
     * phần cứng: io_init() trước tiên để DO tắt càng sớm càng tốt sau reset
     *************************************************************************/
    esp_err_t err = io_init();
    if (err != ESP_OK) {
        /* không dừng: vẫn mở console để tìm lỗi */
        ESP_LOGE(TAG, "io_init lỗi: %s", esp_err_to_name(err));
    }

    /* TX nghỉ ở mức 1 để module RS485 không phát rác lên bus */
    err = rs485_init(APP_RS485_BAUD);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "rs485_init lỗi: %s", esp_err_to_name(err));
    }

    err = sys_nvs_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs lỗi: %s", esp_err_to_name(err));
    }

    /* Field I/O: đọc cấu hình, đưa DO về OFF qua FSM, tạo hàng đợi sự kiện (task_fio chạy sau) */
    err = app_fio_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "app_fio_init lỗi: %s", esp_err_to_name(err));
    }

    /* mạng: W5500 (nếu có) và Wi-Fi (chỉ khi đã có wifi_ssid, lệnh `wifi set`) */
    err = app_net_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "app_net_init lỗi: %s", esp_err_to_name(err));
    }

    /* Modbus master (khóa bus RS485) và ESP-NOW. Vai trò standalone không cần ESP-NOW.
     * gateway nhận gói và đưa cho task_cloud; node chỉ gửi nên không cần hàm nhận. */
    err = app_modbus_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "app_modbus_init lỗi: %s", esp_err_to_name(err));
    }

    app_role_t role = app_cfg_get_role();
    if (role != APP_ROLE_STANDALONE) {
        err = app_espnow_init((role == APP_ROLE_GATEWAY) ? task_cloud_post_packet : NULL);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "app_espnow_init: %s", esp_err_to_name(err));
        }
    }

    /*************************************************************************
     * thông tin
     *************************************************************************/
    const esp_app_desc_t* app = esp_app_get_description();
    printf("\n[%s] %s %s, build %s %s\n", APP_TITLE, app->project_name, app->version, app->date, app->time);
    printf("[reset reason] %s\n", sys_reset_reason_str());
    printf("[vai trò] %s (đổi bằng lệnh `role`)\n", app_role_str(role));

    /*************************************************************************
     * task
     *************************************************************************/
    ESP_ERROR_CHECK(task_create_table(app_task_table));
}
