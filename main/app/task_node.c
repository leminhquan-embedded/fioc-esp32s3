/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  task node: đọc cảm biến ES35-SW (Modbus RTU qua RS485), gửi ESP-NOW hoặc đưa cho task_cloud
 ******************************************************************************
**/

#include "task_node.h"

#include <stdbool.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "app_cfg.h"
#include "app_espnow.h"
#include "app_fio.h"
#include "app_modbus.h"
#include "task_cloud.h"

static const char* TAG = "task_node";

/*
 * ES35-SW (EPCB): Modbus RTU, mặc định ID 1, 9600 8N1. Function 03 (holding), địa chỉ 0 = nhiệt độ,
 * địa chỉ 1 = độ ẩm, cả hai là số nguyên x10 (theo bài hướng dẫn kết nối PLC Mitsubishi FX5U của EPCB,
 * công cụ tóm tắt đọc ngày 09/12/2026; CHƯA đối chiếu với manual của hãng và CHƯA thử trên cảm biến thật).
 * Nhiệt độ có dấu hay không: manual chưa xem. Tạm coi là int16 (cảm biến đo tới -40 độ C) [ASSUMPTION].
 * Kiểm bằng lệnh `mb read 1 3 0 2` khi có cảm biến.
 */
#define ES35_FN                         (3)
#define ES35_REG_TEMP                   (0)
#define ES35_REG_COUNT                  (2)         /* đọc liền hai thanh ghi: nhiệt độ rồi độ ẩm */

#define NODE_POLL_MS                    (2000)
#define NODE_FAIL_BEFORE_REPORT         (3)         /* lỗi liên tiếp từng này lần mới báo COMM_ERROR */

static node_packet_t s_last_pkt;
static modbus_err_t s_last_err = MODBUS_ERR_TIMEOUT;
static uint32_t s_fail_streak = 0;
static bool s_has_last = false;

bool task_node_last(node_packet_t* pkt, modbus_err_t* err, uint32_t* fail_streak) {
    if (!s_has_last) {
        return false;
    }
    *pkt = s_last_pkt;
    *err = s_last_err;
    *fail_streak = s_fail_streak;
    return true;
}

/* chép AI1, AI2 của chính node vào gói */
static void fill_ai(node_packet_t* pkt) {
    static fio_image_t img;
    app_fio_get_image(&img);

    pkt->ai_has_v = 0;
    for (int i = 0; i < NODE_PACKET_AI_COUNT; i++) {
        const fio_point_t* p = &img.pt[FIO_PT_AI1 + i];
        pkt->ai_st[i] = (uint8_t)p->st;
        if (p->has_v) {
            pkt->ai_has_v |= (uint8_t)(1u << i);
            pkt->ai_ua[i] = (int32_t)lroundf(p->v * 1000.0f);
        }
    }
}


void task_node_handler(void* argv) {
    (void)argv;

    app_role_t role = app_cfg_get_role();
    if (role == APP_ROLE_GATEWAY) {
        /* vai trò gateway không đọc cảm biến */
        vTaskDelete(NULL);
    }

    char node_id[APP_CFG_NODE_ID_SIZE];
    char mb_id_str[8];
    app_cfg_get_str(APP_CFG_NS_SYS, APP_CFG_KEY_NODE_ID, node_id, sizeof(node_id), "node01");
    app_cfg_get_str(APP_CFG_NS_SYS, APP_CFG_KEY_MB_ID, mb_id_str, sizeof(mb_id_str), "1");
    int mb_id = atoi(mb_id_str);
    if (mb_id < 1 || mb_id > 247) {
        mb_id = 1;
    }
    ESP_LOGI(TAG, "vai trò %s, node_id %s, hỏi ES35-SW ID %d mỗi %d ms", app_role_str(role), node_id, mb_id, NODE_POLL_MS);

    uint32_t seq = 0;
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(NODE_POLL_MS));

        uint16_t regs[ES35_REG_COUNT] = { 0 };
        uint8_t exc = 0;
        modbus_err_t err = app_modbus_read((uint8_t)mb_id, ES35_FN, ES35_REG_TEMP, ES35_REG_COUNT, regs, &exc, NULL, NULL);

        node_packet_t pkt = { 0 };
        memcpy(pkt.node_id, node_id, strnlen(node_id, NODE_PACKET_ID_LEN));
        pkt.seq = seq++;                        /* tăng cả khi lỗi: gateway thấy khoảng trống */
        pkt.t_ms = (uint32_t)(esp_timer_get_time() / 1000);

        if (err == MODBUS_OK) {
            s_fail_streak = 0;
            pkt.st = NODE_ST_OK;
            pkt.temp_x10 = (int16_t)regs[0];
            pkt.hum_x10 = regs[1];
        }
        else {
            s_fail_streak++;
            pkt.st = NODE_ST_COMM_ERROR;
            ESP_LOGW(TAG, "đọc ES35-SW lỗi (%lu lần liên tiếp): %s, mã exception %u",
                     (unsigned long)s_fail_streak, modbus_err_str(err), exc);
        }

        fill_ai(&pkt);
        s_last_pkt = pkt;
        s_last_err = err;
        s_has_last = true;

        /* lỗi lẻ tẻ 1-2 lần thì chỉ ghi log, không báo lên: tránh nhấp nháy trên dashboard */
        if (err != MODBUS_OK && s_fail_streak < NODE_FAIL_BEFORE_REPORT) {
            continue;
        }

        if (role == APP_ROLE_NODE) {
            app_espnow_seal(&pkt);
            if (!app_espnow_send(&pkt)) {
                ESP_LOGW(TAG, "chưa gửi được ESP-NOW (chưa sẵn sàng hoặc chưa có peer_mac)");
            }
        }
        else {
            task_cloud_post_packet(&pkt);       /* standalone: tự đẩy lên MQTT */
        }
    }
}
