/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   08/12/2026
 * @brief:  cấu hình dạng chuỗi lưu trong NVS (SSID, mật khẩu, địa chỉ broker, mã thiết bị)
 ******************************************************************************
**/

#ifndef __APP_CFG_H__
#define __APP_CFG_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

/*
 * Tên namespace và khóa theo docs/ARCHITECTURE.md mục 7.6 (khóa NVS tối đa 15 ký tự).
 * Giá trị chỉ nằm trong NVS của chip, không nằm trong code hay git.
 */
#define APP_CFG_NS_SYS                  "sys"
#define APP_CFG_KEY_DEV_ID              "dev_id"

#define APP_CFG_NS_NET                  "net"
#define APP_CFG_KEY_WIFI_SSID           "wifi_ssid"
#define APP_CFG_KEY_WIFI_PASS           "wifi_pass"
#define APP_CFG_KEY_MQTT_URI            "mqtt_uri"
#define APP_CFG_KEY_ETH_EN              "eth_en"        /* "0" = không dùng W5500; mặc định "1" */
#define APP_CFG_KEY_ETH_BACK_S          "eth_back_s"    /* Ethernet giữ IP bao lâu (s) mới chuyển sang; mặc định "5" */
#define APP_CFG_KEY_SNTP                "sntp_srv"      /* mặc định "pool.ntp.org" */

/* Field I/O (app_fio), đổi bằng lệnh `fio set`, có hiệu lực sau reboot */
#define APP_CFG_NS_FIO                  "fio"
#define APP_CFG_KEY_DI_DEB              "di_deb"        /* số mẫu 10 ms chống dội DI, mặc định 3 */
#define APP_CFG_KEY_AI_FILT             "ai_filt"       /* số mẫu trung bình AI (mỗi kênh 20 ms/mẫu), mặc định 4 */
#define APP_CFG_KEY_DO_OL               "do_ol"         /* "1" = báo hở tải DO khi tắt (cần điện trở kéo lên), mặc định "0" */
#define APP_CFG_KEY_DO_FS_S             "do_fs_s"       /* giây mất broker trước khi failsafe, mặc định 30 */
                                                        /* "do1_fs", "do2_fs": "off" (mặc định) | "hold" */
                                                        /* "ai1_gain", "ai1_off", "ai2_gain", "ai2_off": hiệu chuẩn (lệnh `ai cal`) */

/* node / gateway (docs/NODE_GATEWAY_PLAN.md) */
#define APP_CFG_KEY_ROLE                "role"          /* namespace sys */
#define APP_CFG_KEY_NODE_ID             "node_id"       /* namespace sys: tên node, vào topic fioc/<node_id>/ */
#define APP_CFG_KEY_MB_ID               "mb_id"         /* namespace sys: địa chỉ Modbus của ES35-SW */
#define APP_CFG_KEY_PEER_MAC            "peer_mac"      /* namespace net: MAC bên kia của ESP-NOW */

/* vai trò của con S3 này, đặt bằng lệnh `role`, đổi cần reboot */
typedef enum {
    APP_ROLE_GATEWAY = 0,       /* nhận gói ESP-NOW từ node, đẩy lên MQTT (mặc định) */
    APP_ROLE_NODE,              /* đọc ES35-SW qua RS485, gửi ESP-NOW, không dùng MQTT */
    APP_ROLE_STANDALONE,        /* đọc ES35-SW và tự đẩy lên MQTT, không cần ESP-NOW */
} app_role_t;

/* kích thước buffer (gồm ký tự kết thúc '\0') */
#define APP_CFG_SSID_SIZE               (33)        /* chuẩn Wi-Fi: SSID tối đa 32 byte */
#define APP_CFG_PASS_SIZE               (65)        /* WPA2: mật khẩu tối đa 63 ký tự */
#define APP_CFG_URI_SIZE                (129)
#define APP_CFG_DEV_ID_SIZE             (17)
#define APP_CFG_NODE_ID_SIZE            (9)         /* 8 ký tự: vừa với trường node_id của gói ESP-NOW */
#define APP_CFG_MAC_SIZE                (18)        /* "AA:BB:CC:DD:EE:FF" */

/* Đọc chuỗi. Chưa có trong NVS thì chép def (hoặc chuỗi rỗng nếu def = NULL) vào out.
 * Trả ESP_OK cả khi dùng giá trị mặc định; chỉ trả lỗi khi NVS hỏng hoặc out quá nhỏ. */
extern esp_err_t app_cfg_get_str(const char* ns, const char* key, char* out, size_t out_size, const char* def);

/* Ghi chuỗi rồi commit ngay */
extern esp_err_t app_cfg_set_str(const char* ns, const char* key, const char* value);

/* vai trò trong NVS; chưa đặt hoặc sai thì APP_ROLE_GATEWAY */
extern app_role_t app_cfg_get_role(void);
extern const char* app_role_str(app_role_t role);

/* tên node hợp lệ: A-Z a-z 0-9 _ - , 1..max_len ký tự (dùng cho dev_id, node_id) */
extern bool app_cfg_name_valid(const char* s, size_t max_len);

#ifdef __cplusplus
}
#endif

#endif /* __APP_CFG_H__ */
