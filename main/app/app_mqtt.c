/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  MQTT client (esp-mqtt): nối broker, LWT, status, publish theo topic fioc/<id>/<leaf>
 ******************************************************************************
**/

#include "app_mqtt.h"

#include <stdio.h>
#include <string.h>

#include "esp_app_desc.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "mqtt_client.h"

#include "app_cfg.h"
#include "app_net.h"
#include "app_wifi.h"
#include "sys_cfg.h"

static const char* TAG = "app_mqtt";

#define MQTT_TOPIC_SIZE                 (64)

static esp_mqtt_client_handle_t s_client = NULL;
static app_mqtt_cmd_cb_t s_on_cmd = NULL;
static volatile bool s_connected = false;
static volatile uint32_t s_tx_count = 0;
static volatile uint32_t s_rx_count = 0;

static char s_dev_id[APP_CFG_DEV_ID_SIZE];
static char s_uri[APP_CFG_URI_SIZE];
static char s_client_id[APP_CFG_DEV_ID_SIZE + 8];
static char s_topic_status[MQTT_TOPIC_SIZE];            /* cũng là topic của LWT */
static char s_topic_cmd[MQTT_TOPIC_SIZE];

/* đường mạng mà client hiện tại được bind vào (app_net.h giải thích vì sao phải bind) */
static struct ifreq s_ifr;
static uint32_t s_client_path_seq = 0;
static volatile uint32_t s_reconnects = 0;

/*****************************************************************************
 * publish
 *****************************************************************************/
bool app_mqtt_publish(const char* who, const char* leaf, const char* payload, int len, int qos, bool retain) {
    if (!s_connected) {
        return false;
    }

    char topic[MQTT_TOPIC_SIZE];
    snprintf(topic, sizeof(topic), "fioc/%s/%s", (who != NULL) ? who : s_dev_id, leaf);

    if (esp_mqtt_client_publish(s_client, topic, payload, len, qos, retain) < 0) {
        ESP_LOGW(TAG, "publish %s lỗi", topic);
        return false;
    }
    s_tx_count++;
    return true;
}

/*****************************************************************************
 * event của esp-mqtt (chạy trong task của esp-mqtt)
 *****************************************************************************/
static void on_connected(void) {
    ESP_LOGI(TAG, "đã nối broker %s", s_uri);
    s_connected = true;
    esp_mqtt_client_subscribe_single(s_client, s_topic_cmd, 1);

    /* status retained: ghi đè bản "offline" (LWT) hoặc bản cũ của lần chạy trước.
     * Không có uptime: bản retained không tự cập nhật, uptime sẽ sai sau vài giây. */
    char ip[16];
    app_net_ip_str(ip, sizeof(ip));
    const char* path = app_net_path_str(app_net_path());

    char st[112];
    int n = snprintf(st, sizeof(st), "online fw=%s net=%s ip=%s rssi=%d",
                     esp_app_get_description()->version, path, ip, app_wifi_rssi());
    if (n > 0 && (size_t)n < sizeof(st)) {
        app_mqtt_publish(NULL, "status", st, n, 1, true);
    }

    /* event mỗi lần nối broker: đường nào, lần thứ mấy (đo thời gian chuyển đường cho demo) */
    char ev[160];
    n = snprintf(ev, sizeof(ev), "{\"type\":\"net\",\"path\":\"%s\",\"ip\":\"%s\",\"connects\":%lu,\"t\":%lld,\"tv\":false}",
                 path, ip, (unsigned long)s_reconnects, (long long)sys_uptime_ms());
    if (n > 0 && (size_t)n < sizeof(ev)) {
        app_mqtt_publish(NULL, "event", ev, n, 1, false);
    }
}

static void on_data(const esp_mqtt_event_handle_t ev) {
    /* cmd là topic duy nhất đã subscribe. Bản tin dài bị esp-mqtt chia mảnh: chỉ xử lý mảnh đầu. */
    if (ev->current_data_offset != 0 || s_on_cmd == NULL) {
        return;
    }

    s_rx_count++;
    if (ev->total_data_len > APP_MQTT_CMD_MAX) {
        s_on_cmd(NULL, 0, true);
        return;
    }

    char buf[APP_MQTT_CMD_MAX + 1];
    memcpy(buf, ev->data, ev->data_len);
    buf[ev->data_len] = '\0';
    s_on_cmd(buf, (size_t)ev->data_len, false);
}

static void mqtt_event_handler(void* arg, esp_event_base_t base, int32_t id, void* data) {
    (void)arg;
    (void)base;
    esp_mqtt_event_handle_t ev = (esp_mqtt_event_handle_t)data;

    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        s_reconnects++;
        on_connected();
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "mất kết nối broker");
        s_connected = false;
        break;

    case MQTT_EVENT_DATA:
        on_data(ev);
        break;

    case MQTT_EVENT_ERROR:
        if (ev->error_handle != NULL) {
            ESP_LOGW(TAG, "lỗi MQTT loại %d, mã từ chối %d, errno %d", ev->error_handle->error_type,
                     ev->error_handle->connect_return_code, ev->error_handle->esp_transport_sock_errno);
        }
        break;

    default:
        break;
    }
}

/*****************************************************************************
 * public
 *****************************************************************************/
esp_err_t app_mqtt_init(app_mqtt_cmd_cb_t on_cmd) {
    s_on_cmd = on_cmd;

    app_cfg_get_str(APP_CFG_NS_SYS, APP_CFG_KEY_DEV_ID, s_dev_id, sizeof(s_dev_id), "dev01");
    app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_MQTT_URI, s_uri, sizeof(s_uri), NULL);

    snprintf(s_client_id, sizeof(s_client_id), "fioc-%s", s_dev_id);
    snprintf(s_topic_status, sizeof(s_topic_status), "fioc/%s/status", s_dev_id);
    snprintf(s_topic_cmd, sizeof(s_topic_cmd), "fioc/%s/cmd", s_dev_id);

    if (s_uri[0] == '\0') {
        ESP_LOGW(TAG, "chưa có mqtt_uri: gõ `mqtt set mqtt://<IP laptop>:1883` rồi `reboot`");
    }
    return ESP_OK;
}

void app_mqtt_tick(void) {
    if (s_uri[0] == '\0') {
        return;
    }

    /* đổi đường mạng: socket cũ gắn với interface cũ, hủy client rồi tạo lại trên đường mới */
    if (s_client != NULL && s_client_path_seq != app_net_path_seq()) {
        ESP_LOGI(TAG, "đường mạng đổi sang %s: nối lại broker", app_net_path_str(app_net_path()));
        esp_mqtt_client_destroy(s_client);      /* gọi từ task_cloud, không phải từ task của esp-mqtt */
        s_client = NULL;
        s_connected = false;
    }

    if (s_client != NULL || !app_net_has_ip()) {
        return;
    }

    memset(&s_ifr, 0, sizeof(s_ifr));
    if (!app_net_ifname(s_ifr.ifr_name, sizeof(s_ifr.ifr_name))) {
        return;
    }
    s_client_path_seq = app_net_path_seq();

    /* LWT = "offline" (retained, QoS 1): broker tự gửi khi thiết bị mất kết nối đột ngột */
    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = s_uri,
        .credentials.client_id = s_client_id,
        .session.keepalive = 15,
        .session.last_will = {
            .topic = s_topic_status,
            .msg = "offline",
            .msg_len = 7,
            .qos = 1,
            .retain = true,
        },
        .network.reconnect_timeout_ms = 5000,
        .network.if_name = &s_ifr,
    };

    s_client = esp_mqtt_client_init(&cfg);
    if (s_client == NULL) {
        ESP_LOGE(TAG, "esp_mqtt_client_init lỗi (mqtt_uri sai dạng?)");
        return;
    }
    esp_mqtt_client_register_event(s_client, MQTT_EVENT_ANY, mqtt_event_handler, NULL);
    ESP_ERROR_CHECK(esp_mqtt_client_start(s_client));
    ESP_LOGI(TAG, "nối broker qua %s (%s)", app_net_path_str(app_net_path()), s_ifr.ifr_name);
}

bool app_mqtt_connected(void) {
    return s_connected;
}

void app_mqtt_stats(uint32_t* tx_count, uint32_t* rx_count) {
    *tx_count = s_tx_count;
    *rx_count = s_rx_count;
}
