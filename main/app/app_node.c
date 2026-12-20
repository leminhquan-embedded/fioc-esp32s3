/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  theo dõi node ES35-SW phía gateway: nhận gói, đẩy fioc/<node_id>/{data,status,event}, phát hiện STALE
 ******************************************************************************
**/

#include "app_node.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"

#include "app_cfg.h"
#include "app_fio.h"
#include "app_mqtt.h"
#include "sys_cfg.h"

static const char* TAG = "app_node";

#define NODE_STALE_MS                   (10000)     /* quá 10 s không có gói thì st = STALE */
#define NODE_BUF_SIZE                   (512)

/* chỉ theo dõi một node (docs/NODE_GATEWAY_PLAN.md) */
static struct {
    bool known;
    bool stale;
    bool status_pub;                    /* status "online" đã lên broker (mất kết nối thì gửi lại) */
    char id[NODE_PACKET_ID_LEN + 1];
    uint32_t last_seq;
    int64_t last_rx_ms;
} s_node;

/* số x10 -> chữ có một số lẻ: 255 -> "25.5", -5 -> "-0.5" (không dùng float) */
static void fmt_x10(char* out, size_t size, int val_x10) {
    int a = (val_x10 < 0) ? -val_x10 : val_x10;
    snprintf(out, size, "%s%d.%d", (val_x10 < 0) ? "-" : "", a / 10, a % 10);
}

/* µA -> "12.447" (mA, 3 số lẻ, không dùng float) */
static void fmt_ua(char* out, size_t size, int32_t ua) {
    int32_t a = (ua < 0) ? -ua : ua;
    snprintf(out, size, "%s%ld.%03ld", (ua < 0) ? "-" : "", (long)(a / 1000), (long)(a % 1000));
}

/* data: TEMP, HUM (ES35 qua Modbus) và AI1, AI2 (4-20 mA của node), mỗi điểm {v, st, seq, t, tv}.
 * stale = true: gateway lâu không nhận gói, mọi điểm v = null, st = STALE (p không được dùng).
 * TEMP/HUM: st theo p->st. AI: st theo ai_st của từng kênh, v có khi bit ai_has_v bật. */
static void publish_data(const node_packet_t* p, bool stale) {
    static const char* const name[4] = { "TEMP", "HUM", "AI1", "AI2" };
    char v[4][16];
    const char* st[4];
    for (int i = 0; i < 4; i++) {
        strcpy(v[i], "null");
        st[i] = "STALE";
    }

    if (!stale) {
        bool mb_ok = (p->st == NODE_ST_OK);
        st[0] = st[1] = mb_ok ? "OK" : "COMM_ERROR";
        if (mb_ok) {
            fmt_x10(v[0], sizeof(v[0]), p->temp_x10);
            fmt_x10(v[1], sizeof(v[1]), p->hum_x10);
        }
        for (int i = 0; i < NODE_PACKET_AI_COUNT; i++) {
            uint8_t s = p->ai_st[i];
            st[2 + i] = (s <= FIO_ST_COMM_ERROR) ? fio_status_str((fio_status_t)s) : "COMM_ERROR";
            if (p->ai_has_v & (1u << i)) {
                fmt_ua(v[2 + i], sizeof(v[2 + i]), p->ai_ua[i]);
            }
        }
    }

    char buf[NODE_BUF_SIZE];
    long long t = (long long)sys_uptime_ms();
    int n = 0;
    for (int i = 0; i < 4 && n >= 0 && (size_t)n < sizeof(buf); i++) {
        n += snprintf(buf + n, sizeof(buf) - n,
                      "%s\"%s\":{\"v\":%s,\"st\":\"%s\",\"seq\":%lu,\"t\":%lld,\"tv\":false}",
                      (i == 0) ? "{" : ",", name[i], v[i], st[i], (unsigned long)s_node.last_seq, t);
    }
    if (n > 0 && (size_t)n + 1 < sizeof(buf)) {     /* chừa chỗ cho '}' */
        buf[n++] = '}';
        buf[n] = '\0';
        app_mqtt_publish(s_node.id, "data", buf, n, 0, false);
    }
}

/* status retained của node do gateway phán đoán: gói tới đều = online, mất gói = offline */
static void publish_status(bool online) {
    s_node.status_pub = online && app_mqtt_connected();
    app_mqtt_publish(s_node.id, "status", online ? "online" : "offline", online ? 6 : 7, 1, true);

    char buf[NODE_BUF_SIZE];
    int n = snprintf(buf, sizeof(buf), "{\"type\":\"node\",\"id\":\"%s\",\"online\":%s,\"t\":%lld,\"tv\":false}",
                     s_node.id, online ? "true" : "false", (long long)sys_uptime_ms());
    if (n > 0 && (size_t)n < sizeof(buf)) {
        ESP_LOGI(TAG, "event %s", buf);
        app_mqtt_publish(s_node.id, "event", buf, n, 1, false);
    }
}

void app_node_on_packet(const node_packet_t* p) {
    /* node_id trong gói không bắt buộc có '\0': chép ra rồi kiểm ký tự để dùng trong topic an toàn */
    char id[NODE_PACKET_ID_LEN + 1] = { 0 };
    memcpy(id, p->node_id, NODE_PACKET_ID_LEN);
    if (!app_cfg_name_valid(id, NODE_PACKET_ID_LEN)) {
        ESP_LOGW(TAG, "bỏ gói có node_id không hợp lệ");
        return;
    }

    bool was_online = s_node.known && !s_node.stale && strcmp(s_node.id, id) == 0;
    strcpy(s_node.id, id);
    s_node.known = true;
    s_node.last_seq = p->seq;
    s_node.last_rx_ms = sys_uptime_ms();
    s_node.stale = false;

    /* chưa nối broker thì không gửi lại mỗi gói (tránh spam event); app_node_tick gửi khi broker nối lại */
    if (!was_online || (!s_node.status_pub && app_mqtt_connected())) {
        publish_status(true);
    }

    publish_data(p, false);
}

void app_node_tick(void) {
    if (!s_node.known) {
        return;
    }

    if (!app_mqtt_connected()) {
        s_node.status_pub = false;
    }
    else if (!s_node.stale && !s_node.status_pub) {
        publish_status(true);               /* vừa nối lại broker: gửi lại status online */
    }

    if (!s_node.stale && sys_uptime_ms() - s_node.last_rx_ms > NODE_STALE_MS) {
        s_node.stale = true;
        publish_status(false);
    }
    if (s_node.stale) {
        publish_data(NULL, true);
    }
}
