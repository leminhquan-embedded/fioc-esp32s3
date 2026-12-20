/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  chọn đường mạng: Ethernet W5500 khi cắm cáp, không thì Wi-Fi (D-FW14)
 ******************************************************************************
**/

#ifndef __APP_NET_H__
#define __APP_NET_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

/*
 * Quy tắc (docs/ARCHITECTURE.md mục 7.5, D-FW14):
 *   - Ethernet có link và giữ IP liên tục eth_back_s giây (mặc định 5) -> dùng Ethernet.
 *   - Rút cáp (link down) -> chuyển ngay sang Wi-Fi nếu Wi-Fi có IP.
 *   - Hai đường cùng chạy nền.
 * Vì sao phải bind socket MQTT vào interface: lwIP (ip4_route trong ESP-IDF 5.5.3) chọn interface theo
 * subnet trước rồi mới tới default route, nên khi Wi-Fi và Ethernet cùng một router thì đổi default route
 * không làm đổi đường. app_mqtt tạo lại client và bind vào interface của đường đang chọn (app_net_ifname).
 */

typedef enum {
    APP_NET_NONE = 0,
    APP_NET_WIFI,
    APP_NET_ETH,
} app_net_path_t;

/* esp_netif_init, event loop mặc định, W5500 (nếu eth_en != "0"), Wi-Fi (nếu có SSID). Gọi một lần sau sys_nvs_init(). */
extern esp_err_t app_net_init(void);

/* gọi mỗi 100 ms (task_cloud): chọn đường */
extern void app_net_tick(void);

extern app_net_path_t app_net_path(void);
extern const char* app_net_path_str(app_net_path_t p);
extern bool app_net_has_ip(void);

/* IP của đường đang dùng ("0.0.0.0" nếu chưa có) */
extern void app_net_ip_str(char* out, size_t out_size);

/* tên interface lwIP của đường đang dùng (vd "st1", "en1"); false nếu chưa có đường */
extern bool app_net_ifname(char* out, size_t out_size);

/* tăng 1 mỗi lần đổi đường (kể cả từ "không có đường" sang có) */
extern uint32_t app_net_path_seq(void);

typedef struct {
    bool eth_present;           /* W5500 trả lời, driver đã chạy */
    bool eth_link;
    bool eth_has_ip;
    char eth_ip[16];
    uint32_t path_changes;
    int64_t last_change_ms;     /* ms từ lúc boot */
} app_net_info_t;

extern void app_net_info(app_net_info_t* out);

#ifdef __cplusplus
}
#endif

#endif /* __APP_NET_H__ */
