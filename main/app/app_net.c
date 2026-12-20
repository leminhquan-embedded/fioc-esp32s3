/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  chọn đường mạng: Ethernet W5500 khi cắm cáp, không thì Wi-Fi (D-FW14)
 ******************************************************************************
**/

#include "app_net.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_eth.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"

#include "app_cfg.h"
#include "app_wifi.h"
#include "eth_w5500.h"
#include "sys_cfg.h"

static const char* TAG = "app_net";

static esp_netif_t* s_eth_netif = NULL;
static esp_eth_handle_t s_eth = NULL;
static volatile bool s_eth_link = false;
static volatile bool s_eth_ip = false;
static volatile int64_t s_eth_stable_since = 0;     /* ms: thời điểm có cả link lẫn IP */
static volatile uint32_t s_eth_ip_addr = 0;
static int64_t s_eth_back_ms = 5000;

static app_net_path_t s_path = APP_NET_NONE;
static uint32_t s_path_seq = 0;
static int64_t s_last_change_ms = 0;

/*****************************************************************************
 * event Ethernet (chạy trong task event loop của IDF)
 *****************************************************************************/
static void eth_event_handler(void* arg, esp_event_base_t base, int32_t id, void* data) {
    (void)arg;
    (void)data;

    if (base == ETH_EVENT && id == ETHERNET_EVENT_CONNECTED) {
        ESP_LOGI(TAG, "Ethernet link up");
        s_eth_link = true;
        s_eth_stable_since = sys_uptime_ms();       /* DHCP có thể giữ IP cũ: đếm lại từ lúc cắm */
    }
    else if (base == ETH_EVENT && id == ETHERNET_EVENT_DISCONNECTED) {
        ESP_LOGW(TAG, "Ethernet link down (rút cáp?)");
        s_eth_link = false;
    }
    else if (base == IP_EVENT && id == IP_EVENT_ETH_GOT_IP) {
        const ip_event_got_ip_t* ev = (const ip_event_got_ip_t*)data;
        s_eth_ip_addr = ev->ip_info.ip.addr;
        s_eth_ip = true;
        s_eth_stable_since = sys_uptime_ms();
        ESP_LOGI(TAG, "Ethernet có IP " IPSTR, IP2STR(&ev->ip_info.ip));
    }
    else if (base == IP_EVENT && id == IP_EVENT_ETH_LOST_IP) {
        s_eth_ip = false;
    }
}

static esp_err_t eth_start(void) {
    esp_err_t err = eth_w5500_init(&s_eth);
    if (err != ESP_OK) {
        return err;
    }

    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_ETH();
    s_eth_netif = esp_netif_new(&cfg);
    if (s_eth_netif == NULL) {
        return ESP_FAIL;
    }
    ESP_ERROR_CHECK(esp_netif_attach(s_eth_netif, esp_eth_new_netif_glue(s_eth)));
    ESP_ERROR_CHECK(esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, eth_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, eth_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_LOST_IP, eth_event_handler, NULL));
    return esp_eth_start(s_eth);
}

/*****************************************************************************
 * public
 *****************************************************************************/
esp_err_t app_net_init(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    char v[8];
    app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_ETH_BACK_S, v, sizeof(v), "5");
    int back_s = atoi(v);
    s_eth_back_ms = (int64_t)((back_s < 0) ? 0 : (back_s > 60) ? 60 : back_s) * 1000;

    app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_ETH_EN, v, sizeof(v), "1");
    if (strcmp(v, "0") != 0) {
        esp_err_t err = eth_start();
        if (err != ESP_OK) {
            /* không dừng: board vẫn chạy bằng Wi-Fi */
            ESP_LOGW(TAG, "không dùng được Ethernet (%s); chỉ dùng Wi-Fi", esp_err_to_name(err));
        }
    }
    else {
        ESP_LOGI(TAG, "Ethernet tắt (eth_en = 0)");
    }

    return app_wifi_init();
}

static esp_netif_t* path_netif(app_net_path_t p) {
    return (p == APP_NET_ETH) ? s_eth_netif : (p == APP_NET_WIFI) ? app_wifi_netif() : NULL;
}

void app_net_tick(void) {
    int64_t now = sys_uptime_ms();
    bool eth_ok = s_eth_netif != NULL && s_eth_link && s_eth_ip && (now - s_eth_stable_since >= s_eth_back_ms);
    bool wifi_ok = app_wifi_has_ip();

    app_net_path_t want = eth_ok ? APP_NET_ETH : wifi_ok ? APP_NET_WIFI : APP_NET_NONE;
    if (want == s_path) {
        return;
    }

    ESP_LOGI(TAG, "đổi đường mạng: %s -> %s", app_net_path_str(s_path), app_net_path_str(want));
    if (want != APP_NET_NONE) {
        esp_netif_set_default_netif(path_netif(want));
    }
    s_path = want;
    s_path_seq++;
    s_last_change_ms = now;
}

app_net_path_t app_net_path(void) {
    return s_path;
}

const char* app_net_path_str(app_net_path_t p) {
    switch (p) {
    case APP_NET_WIFI:  return "wifi";
    case APP_NET_ETH:   return "eth";
    default:            return "none";
    }
}

bool app_net_has_ip(void) {
    return s_path != APP_NET_NONE;
}

void app_net_ip_str(char* out, size_t out_size) {
    if (s_path == APP_NET_WIFI) {
        app_wifi_ip_str(out, out_size);
        return;
    }
    esp_ip4_addr_t ip = { .addr = (s_path == APP_NET_ETH) ? s_eth_ip_addr : 0 };
    snprintf(out, out_size, IPSTR, IP2STR(&ip));
}

bool app_net_ifname(char* out, size_t out_size) {
    esp_netif_t* n = path_netif(s_path);
    char name[8] = { 0 };       /* tên lwIP: 2 ký tự + số, vd "st2" */
    /* so độ dài tên thật, không so cỡ buffer: ifr_name chỉ có IFNAMSIZ = 6 byte < 8,
     * so cỡ buffer làm hàm luôn trả false và MQTT không bao giờ được khởi tạo (lỗi 19/12/2026) */
    if (n == NULL || esp_netif_get_netif_impl_name(n, name) != ESP_OK || strlen(name) >= out_size) {
        return false;
    }
    strcpy(out, name);
    return true;
}

uint32_t app_net_path_seq(void) {
    return s_path_seq;
}

void app_net_info(app_net_info_t* out) {
    esp_ip4_addr_t ip = { .addr = s_eth_ip ? s_eth_ip_addr : 0 };
    out->eth_present = (s_eth_netif != NULL);
    out->eth_link = s_eth_link;
    out->eth_has_ip = s_eth_ip;
    snprintf(out->eth_ip, sizeof(out->eth_ip), IPSTR, IP2STR(&ip));
    out->path_changes = s_path_seq;
    out->last_change_ms = s_last_change_ms;
}
