/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  ESP-NOW giữa node và gateway: gửi / nhận gói node_packet_t, lọc theo MAC
 ******************************************************************************
**/

#include "app_espnow.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_mac.h"
#include "esp_now.h"
#include "esp_wifi.h"

#include "app_cfg.h"
#include "app_wifi.h"
#include "modbus_rtu.h"

static const char* TAG = "espnow";

static bool s_ready = false;
static bool s_has_peer = false;
static uint8_t s_peer_mac[ESP_NOW_ETH_ALEN];
static app_espnow_rx_cb_t s_rx_cb = NULL;
static volatile app_espnow_stats_t s_stats;

/* "AA:BB:CC:DD:EE:FF" -> 6 byte. Trả false nếu sai dạng. */
static bool mac_parse(const char* s, uint8_t out[6]) {
    unsigned v[6];
    char tail;
    if (sscanf(s, "%x:%x:%x:%x:%x:%x%c", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &tail) != 6) {
        return false;
    }
    for (int i = 0; i < 6; i++) {
        if (v[i] > 0xFF) {
            return false;
        }
        out[i] = (uint8_t)v[i];
    }
    return true;
}

static void mac_str(const uint8_t m[6], char* out, size_t n) {
    snprintf(out, n, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
}

/*****************************************************************************
 * callback của ESP-NOW (chạy trong task Wi-Fi của IDF)
 *****************************************************************************/
static void on_send(const esp_now_send_info_t* info, esp_now_send_status_t status) {
    (void)info;
    if (status == ESP_NOW_SEND_SUCCESS) {
        s_stats.tx_ok++;
    }
    else {
        s_stats.tx_fail++;
    }
}

static void on_recv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
    if (len != (int)sizeof(node_packet_t)) {
        s_stats.rx_bad++;
        return;
    }

    node_packet_t pkt;
    memcpy(&pkt, data, sizeof(pkt));

    uint16_t crc = modbus_crc16((const uint8_t*)&pkt, sizeof(pkt) - sizeof(pkt.crc16));
    if (pkt.magic != NODE_PACKET_MAGIC || pkt.ver != NODE_PACKET_VER || pkt.crc16 != crc) {
        s_stats.rx_bad++;
        return;
    }

    /* ESP-NOW mặc định không mã hóa: chỉ nhận từ MAC đã đặt */
    if (!s_has_peer || memcmp(info->src_addr, s_peer_mac, ESP_NOW_ETH_ALEN) != 0) {
        s_stats.rx_foreign++;
        if (s_stats.rx_foreign == 1 || s_stats.rx_foreign % 30 == 0) {
            char m[18];
            mac_str(info->src_addr, m, sizeof(m));
            ESP_LOGW(TAG, "gói từ MAC %s chưa nằm trong peer. Nếu đúng node của bạn: `espnow peer %s` rồi `reboot`", m, m);
        }
        return;
    }

    s_stats.rx_ok++;
    if (s_rx_cb != NULL) {
        s_rx_cb(&pkt);
    }
}

/*****************************************************************************
 * public
 *****************************************************************************/
esp_err_t app_espnow_init(app_espnow_rx_cb_t rx_cb) {
    if (!app_wifi_configured()) {
        ESP_LOGW(TAG, "Wi-Fi chưa bật (chưa có wifi_ssid), ESP-NOW không chạy");
        return ESP_ERR_INVALID_STATE;
    }

    s_rx_cb = rx_cb;

    char mac[APP_CFG_MAC_SIZE];
    app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_PEER_MAC, mac, sizeof(mac), NULL);
    s_has_peer = (mac[0] != '\0') && mac_parse(mac, s_peer_mac);
    if (!s_has_peer) {
        ESP_LOGW(TAG, "chưa có peer_mac hợp lệ: gõ `espnow peer <MAC bên kia>` rồi `reboot`");
    }

    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_send_cb(on_send));
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));

    /* gửi cần đăng ký peer; channel = 0 nghĩa là dùng kênh Wi-Fi đang nối */
    if (s_has_peer) {
        esp_now_peer_info_t peer = { 0 };
        memcpy(peer.peer_addr, s_peer_mac, ESP_NOW_ETH_ALEN);
        peer.channel = 0;
        peer.ifidx = WIFI_IF_STA;
        peer.encrypt = false;
        ESP_ERROR_CHECK(esp_now_add_peer(&peer));
    }

    s_ready = true;
    char own[18];
    app_espnow_own_mac_str(own, sizeof(own));
    ESP_LOGI(TAG, "ESP-NOW sẵn sàng, MAC của mình %s", own);
    return ESP_OK;
}

void app_espnow_seal(node_packet_t* pkt) {
    pkt->magic = NODE_PACKET_MAGIC;
    pkt->ver = NODE_PACKET_VER;
    pkt->crc16 = modbus_crc16((const uint8_t*)pkt, sizeof(*pkt) - sizeof(pkt->crc16));
}

bool app_espnow_send(const node_packet_t* pkt) {
    if (!s_ready || !s_has_peer) {
        return false;
    }
    return esp_now_send(s_peer_mac, (const uint8_t*)pkt, sizeof(*pkt)) == ESP_OK;
}

void app_espnow_own_mac_str(char* out, size_t out_size) {
    uint8_t m[6] = { 0 };
    esp_read_mac(m, ESP_MAC_WIFI_STA);
    mac_str(m, out, out_size);
}

bool app_espnow_mac_valid(const char* s) {
    uint8_t unused[6];
    return mac_parse(s, unused);
}

bool app_espnow_ready(void) {
    return s_ready;
}

void app_espnow_stats(app_espnow_stats_t* out) {
    out->tx_ok = s_stats.tx_ok;
    out->tx_fail = s_stats.tx_fail;
    out->rx_ok = s_stats.rx_ok;
    out->rx_bad = s_stats.rx_bad;
    out->rx_foreign = s_stats.rx_foreign;
}
