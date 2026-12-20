/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  MQTT client (esp-mqtt): nối broker, LWT, status, publish theo topic fioc/<id>/<leaf>
 ******************************************************************************
**/

#ifndef __APP_MQTT_H__
#define __APP_MQTT_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#define APP_MQTT_CMD_MAX                (160)   /* cmd dài hơn thì báo overflow */

/* Hàm nhận cmd. Chạy trong task của esp-mqtt (IDF tự tạo): chỉ bỏ vào queue, không xử lý nặng.
 * data có '\0' ở cuối. overflow = true nghĩa là cmd dài quá APP_MQTT_CMD_MAX (data/len không dùng). */
typedef void (*app_mqtt_cmd_cb_t)(const char* data, size_t len, bool overflow);

/* Đọc dev_id và mqtt_uri từ NVS, dựng tên topic. Chưa nối broker. */
extern esp_err_t app_mqtt_init(app_mqtt_cmd_cb_t on_cmd);

/* Gọi định kỳ (100 ms): có Wi-Fi và có mqtt_uri thì tạo client và nối. Gọi thêm lần nào cũng được. */
extern void app_mqtt_tick(void);

extern bool app_mqtt_connected(void);

/* publish lên fioc/<who>/<leaf>. who = NULL là chính thiết bị này (dev_id).
 * Chưa nối broker thì không gửi và trả false (không đệm). */
extern bool app_mqtt_publish(const char* who, const char* leaf, const char* payload, int len, int qos, bool retain);

/* số bản tin đã publish thành công / số cmd đã nhận kể từ lúc boot */
extern void app_mqtt_stats(uint32_t* tx_count, uint32_t* rx_count);

#ifdef __cplusplus
}
#endif

#endif /* __APP_MQTT_H__ */
