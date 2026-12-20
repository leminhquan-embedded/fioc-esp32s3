/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   08/12/2026
 * @brief:  Wi-Fi STA: kết nối bằng SSID / mật khẩu trong NVS, tự kết nối lại
 ******************************************************************************
**/

#ifndef __APP_WIFI_H__
#define __APP_WIFI_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"
#include "esp_netif.h"

/*
 * Không phải task: chạy bằng event của ESP-IDF (esp_event). app_net chọn đường giữa Wi-Fi và Ethernet
 * (docs/ARCHITECTURE.md mục 7.5).
 */

/* Do app_net_init() gọi. Chưa có wifi_ssid trong NVS thì không bật Wi-Fi
 * (vẫn trả ESP_OK), xem app_wifi_configured(). */
extern esp_err_t app_wifi_init(void);

/* netif Wi-Fi STA, NULL nếu Wi-Fi chưa bật */
extern esp_netif_t* app_wifi_netif(void);

/* đã có wifi_ssid trong NVS lúc khởi động? */
extern bool app_wifi_configured(void);

/* đã nối AP và đã có IP? */
extern bool app_wifi_has_ip(void);

/* IP dạng "a.b.c.d" ("0.0.0.0" nếu chưa có) */
extern void app_wifi_ip_str(char* out, size_t out_size);

/* RSSI của AP đang nối (dBm), 0 nếu chưa nối */
extern int app_wifi_rssi(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_WIFI_H__ */
