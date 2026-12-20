/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  ESP-NOW giữa node và gateway: gửi / nhận gói node_packet_t, lọc theo MAC
 ******************************************************************************
**/

#ifndef __APP_ESPNOW_H__
#define __APP_ESPNOW_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "app_node_packet.h"

/* gateway đăng ký hàm nhận gói đã qua kiểm (magic, ver, độ dài, CRC, MAC).
 * Hàm này chạy trong task Wi-Fi của IDF: chỉ làm việc nhẹ (bỏ vào queue). */
typedef void (*app_espnow_rx_cb_t)(const node_packet_t* pkt);

/*
 * Gọi một lần sau app_wifi_init(). Cần Wi-Fi đã bật (có wifi_ssid): ESP-NOW dùng chung radio, và hai con
 * nối cùng một AP thì tự cùng kênh. `peer_mac` trong NVS là MAC bên kia:
 *   node:    MAC của gateway (nơi gửi tới)
 *   gateway: MAC của node (chỉ nhận gói từ MAC này; chưa đặt thì bỏ hết và in MAC lạ ra log)
 */
extern esp_err_t app_espnow_init(app_espnow_rx_cb_t rx_cb);

/* gửi một gói tới peer (role node). Chỉ cho biết đã đưa vào hàng đợi phát, kết quả thật có ở app_espnow_stats() */
extern bool app_espnow_send(const node_packet_t* pkt);

/* điền crc16 cho gói trước khi gửi */
extern void app_espnow_seal(node_packet_t* pkt);

/* MAC Wi-Fi STA của con này, dạng "AA:BB:CC:DD:EE:FF" (đọc được cả khi chưa bật Wi-Fi) */
extern void app_espnow_own_mac_str(char* out, size_t out_size);

extern bool app_espnow_ready(void);

/* chuỗi có đúng dạng MAC "AA:BB:CC:DD:EE:FF" không (cho lệnh `espnow peer`) */
extern bool app_espnow_mac_valid(const char* s);

typedef struct {
    uint32_t tx_ok;             /* gói gửi có ACK của tầng MAC */
    uint32_t tx_fail;
    uint32_t rx_ok;
    uint32_t rx_bad;            /* sai độ dài / magic / CRC */
    uint32_t rx_foreign;        /* đúng khuôn nhưng MAC lạ */
} app_espnow_stats_t;

extern void app_espnow_stats(app_espnow_stats_t* out);

#ifdef __cplusplus
}
#endif

#endif /* __APP_ESPNOW_H__ */
