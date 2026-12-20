/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   08/12/2026
 * @brief:  task cloud: nhịp 100 ms, chọn đường mạng, nhận cmd và gói node từ queue, đẩy data / event lên MQTT
 ******************************************************************************
**/

#include "task_cloud.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "app_cfg.h"
#include "app_cmd.h"
#include "app_fio.h"
#include "app_mqtt.h"
#include "app_net.h"
#include "app_node.h"
#include "app_time.h"

static const char* TAG = "task_cloud";

/*
 * task_cloud chỉ ĐIỀU PHỐI, việc cụ thể nằm ở các module app_*:
 *   app_mqtt  kết nối broker, publish           app_fio   process image và sự kiện (task_fio ghi)
 *   app_cmd   xử lý cmd, trả ack                app_node  theo dõi node ES35-SW
 *   app_net   chọn đường Ethernet / Wi-Fi       app_time  SNTP
 *
 * Mọi thứ đi vào task qua MỘT queue (cmd từ MQTT, gói từ node), và task tự giữ nhịp 100 ms
 * bằng timeout của xQueueReceive. Nhờ vậy không cần mutex giữa các module.
 */

#define CLOUD_TICK_MS                   (100)
#define CLOUD_TICKS_PER_DATA            (10)            /* 10 x 100 ms = 1 s */
#define CLOUD_MSG_QUEUE_LEN             (6)
#define CLOUD_EVENTS_PER_TICK           (8)
#define CLOUD_BUF_SIZE                  (768)

/*****************************************************************************
 * queue (cấp phát tĩnh)
 *****************************************************************************/
typedef enum { MSG_CMD = 0, MSG_NODE } msg_kind_t;

typedef struct {
    msg_kind_t kind;
    union {
        struct {
            bool overflow;
            uint16_t len;
            char data[APP_MQTT_CMD_MAX + 1];
        } cmd;
        node_packet_t node;
    } u;
} cloud_msg_t;

static StaticQueue_t s_queue_ctrl;
static uint8_t s_queue_mem[CLOUD_MSG_QUEUE_LEN * sizeof(cloud_msg_t)];
static QueueHandle_t s_queue = NULL;

static char s_buf[CLOUD_BUF_SIZE];                      /* buffer đóng gói data, chỉ task này dùng */

/* chạy trong task của esp-mqtt: chỉ chép vào queue */
static void on_mqtt_cmd(const char* data, size_t len, bool overflow) {
    cloud_msg_t m = { 0 };
    m.kind = MSG_CMD;
    m.u.cmd.overflow = overflow;
    if (!overflow) {
        m.u.cmd.len = (uint16_t)len;
        memcpy(m.u.cmd.data, data, len + 1);
    }
    if (xQueueSend(s_queue, &m, 0) != pdTRUE) {
        ESP_LOGW(TAG, "queue đầy, bỏ cmd");
    }
}

void task_cloud_post_packet(const node_packet_t* pkt) {
    if (s_queue == NULL) {
        return;
    }
    cloud_msg_t m = { 0 };
    m.kind = MSG_NODE;
    m.u.node = *pkt;
    xQueueSend(s_queue, &m, 0);
}

/*****************************************************************************
 * nhịp 100 ms
 *****************************************************************************/
static void on_tick(uint32_t tick_no) {
    app_net_tick();
    app_time_tick();
    app_mqtt_tick();
    if (app_mqtt_connected()) {
        app_fio_link_alive();               /* failsafe DO: broker còn sống */
    }

    /* sự kiện của Field I/O (DI đổi, DO đổi, trạng thái điểm đổi) -> event (QoS 1).
     * Chưa nối broker thì sự kiện vẫn được lấy ra và in log (không đệm, docs/ARCHITECTURE.md mục 7.5). */
    fio_event_t e;
    for (int i = 0; i < CLOUD_EVENTS_PER_TICK && app_fio_event_get(&e); i++) {
        int n = app_fio_pack_event(s_buf, sizeof(s_buf), &e);
        if (n > 0) {
            ESP_LOGI(TAG, "event %s", s_buf);
            app_mqtt_publish(NULL, "event", s_buf, n, 1, false);
        }
    }

    if (tick_no % CLOUD_TICKS_PER_DATA == 0) {
        /* seq tăng cả khi chưa nối broker: khoảng trống trên dashboard = số mẫu mất */
        static uint32_t seq = 0;
        seq++;

        static fio_image_t img;             /* static: không chiếm stack của task */
        app_fio_get_image(&img);
        int n = app_fio_pack_data(s_buf, sizeof(s_buf), &img, seq);
        if (n > 0) {
            app_mqtt_publish(NULL, "data", s_buf, n, 0, false);
        }
        app_node_tick();
    }
}

void task_cloud_handler(void* argv) {
    (void)argv;

    /* vai trò node chỉ đọc cảm biến và gửi ESP-NOW, không dùng MQTT (cũng để không trùng dev_id với gateway) */
    if (app_cfg_get_role() == APP_ROLE_NODE) {
        ESP_LOGI(TAG, "vai trò node: không chạy MQTT");
        vTaskDelete(NULL);
    }

    s_queue = xQueueCreateStatic(CLOUD_MSG_QUEUE_LEN, sizeof(cloud_msg_t), s_queue_mem, &s_queue_ctrl);
    app_mqtt_init(on_mqtt_cmd);

    uint32_t tick_no = 0;
    TickType_t next = xTaskGetTickCount() + pdMS_TO_TICKS(CLOUD_TICK_MS);

    while (1) {
        TickType_t now = xTaskGetTickCount();
        TickType_t wait = ((int32_t)(next - now) > 0) ? (next - now) : 0;

        cloud_msg_t m;
        if (xQueueReceive(s_queue, &m, wait) == pdTRUE) {
            if (m.kind == MSG_CMD) {
                app_cmd_handle(m.u.cmd.data, m.u.cmd.len, m.u.cmd.overflow);
            }
            else {
                app_node_on_packet(&m.u.node);
            }
            continue;
        }

        next += pdMS_TO_TICKS(CLOUD_TICK_MS);
        tick_no++;
        on_tick(tick_no);
    }
}
