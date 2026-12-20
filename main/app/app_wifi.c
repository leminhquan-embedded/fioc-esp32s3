/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   08/12/2026
 * @brief:  Wi-Fi STA: kết nối bằng SSID / mật khẩu trong NVS, tự kết nối lại
 ******************************************************************************
**/

#include "app_wifi.h"

#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"

#include "app_cfg.h"

static const char* TAG = "app_wifi";

/* kết nối lại: chờ 1 s, rồi 2 s, 4 s ... tối đa 30 s (docs/ARCHITECTURE.md mục 7.5) */
#define WIFI_RETRY_MIN_MS               (1000)
#define WIFI_RETRY_MAX_MS               (30000)

static bool s_configured = false;
static esp_netif_t* s_netif = NULL;
static volatile bool s_has_ip = false;
static volatile uint32_t s_ip_addr = 0;             /* esp_ip4_addr_t.addr */
static uint32_t s_retry_ms = WIFI_RETRY_MIN_MS;
static esp_timer_handle_t s_retry_timer = NULL;

/*****************************************************************************
 * kết nối lại
 *****************************************************************************/
static void retry_timer_cb(void* arg) {
    (void)arg;
    esp_wifi_connect();
}

static void schedule_retry(void) {
    ESP_LOGI(TAG, "thử nối lại sau %lu ms", (unsigned long)s_retry_ms);
    esp_timer_start_once(s_retry_timer, (uint64_t)s_retry_ms * 1000);

    s_retry_ms *= 2;
    if (s_retry_ms > WIFI_RETRY_MAX_MS) {
        s_retry_ms = WIFI_RETRY_MAX_MS;
    }
}

/*****************************************************************************
 * event
 *****************************************************************************/
static void wifi_event_handler(void* arg, esp_event_base_t base, int32_t id, void* data) {
    (void)arg;

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    }
    else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t* ev = (const wifi_event_sta_disconnected_t*)data;
        ESP_LOGW(TAG, "mất kết nối Wi-Fi, mã lý do %d", ev->reason);
        s_has_ip = false;
        schedule_retry();
    }
    else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t* ev = (const ip_event_got_ip_t*)data;
        s_ip_addr = ev->ip_info.ip.addr;
        s_has_ip = true;
        s_retry_ms = WIFI_RETRY_MIN_MS;
        ESP_LOGI(TAG, "đã có IP " IPSTR, IP2STR(&ev->ip_info.ip));
    }
    else if (base == IP_EVENT && id == IP_EVENT_STA_LOST_IP) {
        s_has_ip = false;
    }
}

/*****************************************************************************
 * public
 *****************************************************************************/
esp_err_t app_wifi_init(void) {
    /* esp_netif_init() và event loop mặc định đã được app_net_init() tạo (dùng chung với Ethernet) */
    char ssid[APP_CFG_SSID_SIZE];
    char pass[APP_CFG_PASS_SIZE];
    ESP_ERROR_CHECK(app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_WIFI_SSID, ssid, sizeof(ssid), NULL));
    ESP_ERROR_CHECK(app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_WIFI_PASS, pass, sizeof(pass), NULL));

    if (ssid[0] == '\0') {
        ESP_LOGW(TAG, "chưa có wifi_ssid: gõ `wifi set <ssid> <mật khẩu>` rồi `reboot`");
        return ESP_OK;
    }
    s_configured = true;

    const esp_timer_create_args_t timer_args = { .callback = retry_timer_cb, .name = "wifi_retry" };
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &s_retry_timer));

    s_netif = esp_netif_create_default_wifi_sta();

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_cfg));
    /* mật khẩu đã nằm trong NVS của mình, không để IDF lưu thêm một bản */
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, wifi_event_handler, NULL));

    wifi_config_t cfg = { 0 };
    strncpy((char*)cfg.sta.ssid, ssid, sizeof(cfg.sta.ssid));
    strncpy((char*)cfg.sta.password, pass, sizeof(cfg.sta.password));
    cfg.sta.threshold.authmode = (pass[0] == '\0') ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    cfg.sta.pmf_cfg.capable = true;
    cfg.sta.pmf_cfg.required = false;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
    ESP_ERROR_CHECK(esp_wifi_start());      /* STA_START -> esp_wifi_connect() */

    /* Tắt tiết kiệm điện của Wi-Fi: ở chế độ ngủ, radio có thể bỏ lỡ gói ESP-NOW gửi tới gateway
     * [INFERRED từ tài liệu Espressif, chưa đo]. Thiết bị cấp điện từ nguồn, không dùng pin. */
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    ESP_LOGI(TAG, "Wi-Fi STA khởi động, SSID \"%s\"", ssid);
    return ESP_OK;
}

esp_netif_t* app_wifi_netif(void) {
    return s_netif;
}

bool app_wifi_configured(void) {
    return s_configured;
}

bool app_wifi_has_ip(void) {
    return s_has_ip;
}

void app_wifi_ip_str(char* out, size_t out_size) {
    esp_ip4_addr_t ip = { .addr = s_has_ip ? s_ip_addr : 0 };
    snprintf(out, out_size, IPSTR, IP2STR(&ip));
}

int app_wifi_rssi(void) {
    wifi_ap_record_t ap;
    if (!s_configured || esp_wifi_sta_get_ap_info(&ap) != ESP_OK) {
        return 0;
    }
    return ap.rssi;
}
