/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  giờ thật qua SNTP (board v2 không có RTC, D-FW08); đổi ms từ lúc boot ra giờ UTC
 ******************************************************************************
**/

#include "app_time.h"

#include <stdio.h>
#include <sys/time.h>
#include <time.h>

#include "esp_log.h"
#include "esp_netif_sntp.h"

#include "app_cfg.h"
#include "app_net.h"
#include "sys_cfg.h"

static const char* TAG = "app_time";

#define TIME_SNTP_SRV_SIZE              (48)

static bool s_started = false;
static volatile bool s_valid = false;
static char s_server[TIME_SNTP_SRV_SIZE];      /* esp_netif_sntp giữ con trỏ: phải sống suốt chương trình */

/* chạy trong task SNTP của lwIP */
static void on_sync(struct timeval* tv) {
    (void)tv;
    if (!s_valid) {
        ESP_LOGI(TAG, "đã đồng bộ giờ qua SNTP");
    }
    s_valid = true;
}

void app_time_tick(void) {
    if (s_started || !app_net_has_ip()) {
        return;
    }

    app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_SNTP, s_server, sizeof(s_server), "pool.ntp.org");
    esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG(s_server);
    cfg.sync_cb = on_sync;
    if (esp_netif_sntp_init(&cfg) == ESP_OK) {
        s_started = true;
        ESP_LOGI(TAG, "SNTP khởi động, server %s", s_server);
    }
}

bool app_time_valid(void) {
    return s_valid;
}

bool app_time_uptime_to_unix_ms(int64_t uptime_ms, int64_t* unix_ms) {
    if (!s_valid) {
        return false;
    }
    struct timeval now;
    gettimeofday(&now, NULL);
    int64_t now_unix_ms = (int64_t)now.tv_sec * 1000 + now.tv_usec / 1000;
    *unix_ms = now_unix_ms - (sys_uptime_ms() - uptime_ms);
    return true;
}

void app_time_str(char* out, size_t out_size) {
    if (!s_valid) {
        snprintf(out, out_size, "chưa đồng bộ");
        return;
    }
    time_t t = time(NULL);
    struct tm tm_utc;
    gmtime_r(&t, &tm_utc);
    strftime(out, out_size, "%Y-%m-%d %H:%M:%S UTC", &tm_utc);
}
