/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  Field I/O core: process image (AI, DI, DO), lệnh DO, failsafe, hàng đợi sự kiện
 ******************************************************************************
**/

#include "app_fio.h"

#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_log.h"

#include "app_cfg.h"
#include "app_fio_ai.h"
#include "bts5210.h"
#include "debounce.h"
#include "digital_in.h"
#include "io_cfg.h"
#include "sys_cfg.h"

static const char* TAG = "app_fio";

#define FIO_EV_QUEUE_LEN                (16)
#define FIO_DO_ST_NEED                  (2)     /* ST lỗi 2 mẫu liên tiếp (20 ms) mới khóa */

/*****************************************************************************
 * trạng thái (cấp phát tĩnh)
 *****************************************************************************/
static StaticSemaphore_t s_lock_ctrl;
static SemaphoreHandle_t s_lock = NULL;
static StaticQueue_t s_evq_ctrl;
static uint8_t s_evq_mem[FIO_EV_QUEUE_LEN * sizeof(fio_event_t)];
static QueueHandle_t s_evq = NULL;

static fio_image_t s_img;
static debounce_t s_di_deb[DIGITAL_IN_COUNT];
static do_fsm_t s_do[BTS5210_CH_COUNT];

/* failsafe (docs/ARCHITECTURE.md mục 7.3): DO bật qua MQTT mà mất broker quá fs_s giây thì tắt */
static bool s_fs_hold[BTS5210_CH_COUNT];
static int64_t s_fs_timeout_ms = 30000;
static int64_t s_link_alive_ms = 0;

/*****************************************************************************
 * tiện ích nội bộ (gọi khi đang giữ s_lock)
 *****************************************************************************/
static void push_event(fio_ev_kind_t kind, fio_pt_t pt, bool on, fio_status_t st, fio_src_t src) {
    fio_event_t e = { .kind = kind, .pt = pt, .on = on, .st = st, .src = src, .t_ms = sys_uptime_ms() };
    if (xQueueSend(s_evq, &e, 0) != pdTRUE) {
        s_img.ev_dropped++;
    }
}

static void set_point(fio_pt_t pt, float v, bool has_v, fio_status_t st) {
    fio_point_t* p = &s_img.pt[pt];
    if (p->st != st && pt <= FIO_PT_AI2 && p->st != FIO_ST_NOT_READY) {
        push_event(FIO_EV_STATUS, pt, false, st, FIO_SRC_LOCAL);
    }
    p->v = v;
    p->has_v = has_v;
    p->st = st;
    p->t_ms = sys_uptime_ms();
}

/* đồng bộ chân IN với FSM và cập nhật điểm DO */
static void do_apply(int i) {
    bool on = do_fsm_output(&s_do[i]);
    bts5210_set((bts5210_ch_t)i, on);

    fio_status_t st = FIO_ST_OK;
    if (s_do[i].state == DO_STATE_FAULT) {
        st = FIO_ST_OVERLOAD;
    }
    else if (s_do[i].open_load) {
        st = FIO_ST_OPEN_LOAD;
    }

    fio_point_t* p = &s_img.pt[FIO_PT_DO1 + i];
    if (p->st != st) {
        push_event(FIO_EV_STATUS, (fio_pt_t)(FIO_PT_DO1 + i), on, st, FIO_SRC_LOCAL);
    }
    p->v = on ? 1.0f : 0.0f;
    p->has_v = true;
    p->st = st;
    p->t_ms = sys_uptime_ms();
    s_img.do_state[i] = s_do[i].state;
}

static uint8_t cfg_u8(const char* key, const char* def, uint8_t lo, uint8_t hi) {
    char v[12];
    app_cfg_get_str(APP_CFG_NS_FIO, key, v, sizeof(v), def);
    int n = atoi(v);
    return (uint8_t)((n < lo) ? lo : (n > hi) ? hi : n);
}

/*****************************************************************************
 * khởi tạo
 *****************************************************************************/
esp_err_t app_fio_init(void) {
    s_lock = xSemaphoreCreateMutexStatic(&s_lock_ctrl);
    s_evq = xQueueCreateStatic(FIO_EV_QUEUE_LEN, sizeof(fio_event_t), s_evq_mem, &s_evq_ctrl);
    if (s_lock == NULL || s_evq == NULL) {
        return ESP_FAIL;
    }

    /* cấu hình (namespace "fio", đổi bằng lệnh `fio set`, có hiệu lực sau reboot) */
    uint8_t di_deb = cfg_u8(APP_CFG_KEY_DI_DEB, "3", 1, 50);
    uint8_t ai_filt = cfg_u8(APP_CFG_KEY_AI_FILT, "4", 1, 8);
    bool ol_detect = cfg_u8(APP_CFG_KEY_DO_OL, "0", 0, 1) != 0;
    s_fs_timeout_ms = (int64_t)cfg_u8(APP_CFG_KEY_DO_FS_S, "30", 1, 255) * 1000;

    for (int i = 0; i < DIGITAL_IN_COUNT; i++) {
        debounce_init(&s_di_deb[i], di_deb);
    }
    for (int i = 0; i < BTS5210_CH_COUNT; i++) {
        char key[8] = "do1_fs";
        key[2] = (char)('1' + i);
        char v[8];
        app_cfg_get_str(APP_CFG_NS_FIO, key, v, sizeof(v), "off");
        s_fs_hold[i] = (strcmp(v, "hold") == 0);

        /* khởi động: DO luôn OFF, không khôi phục trạng thái trước reset (D-FW09) */
        do_fsm_init(&s_do[i], FIO_DO_ST_NEED, ol_detect);
        s_img.do_src[i] = FIO_SRC_LOCAL;
        s_img.pt[FIO_PT_DO1 + i].st = FIO_ST_OK;
        do_apply(i);
    }

    s_img.pt[FIO_PT_AI1].st = FIO_ST_NOT_READY;
    s_img.pt[FIO_PT_AI2].st = FIO_ST_NOT_READY;
    s_img.pt[FIO_PT_DI1].st = FIO_ST_NOT_READY;
    s_img.pt[FIO_PT_DI2].st = FIO_ST_NOT_READY;
    fio_ai_init(ai_filt);

    ESP_LOGI(TAG, "DI chống dội %u x 10 ms, AI lọc %u mẫu, DO failsafe %lld s (%s/%s), phát hiện hở tải %s",
             di_deb, ai_filt, s_fs_timeout_ms / 1000, s_fs_hold[0] ? "hold" : "off", s_fs_hold[1] ? "hold" : "off",
             ol_detect ? "bật" : "tắt");
    return ESP_OK;
}

/*****************************************************************************
 * quét 10 ms
 *****************************************************************************/
void app_fio_io_scan(void) {
    xSemaphoreTake(s_lock, portMAX_DELAY);

    for (int i = 0; i < DIGITAL_IN_COUNT; i++) {
        bool on = digital_in_is_on((digital_in_ch_t)i);
        bool first = (s_img.pt[FIO_PT_DI1 + i].st == FIO_ST_NOT_READY);
        bool changed = debounce_update(&s_di_deb[i], on);
        if (first || changed) {
            bool v = debounce_value(&s_di_deb[i]);
            set_point((fio_pt_t)(FIO_PT_DI1 + i), v ? 1.0f : 0.0f, true, FIO_ST_OK);
            if (changed) {
                if (v) {
                    s_img.di_count[i]++;
                }
                push_event(FIO_EV_DI, (fio_pt_t)(FIO_PT_DI1 + i), v, FIO_ST_OK, FIO_SRC_LOCAL);
            }
        }
    }

    int64_t now = sys_uptime_ms();
    for (int i = 0; i < BTS5210_CH_COUNT; i++) {
        bool st_fault = (bts5210_st_level((bts5210_ch_t)i) == DO_ST_FAULT_LEVEL);
        uint8_t ev = do_fsm_update(&s_do[i], st_fault);
        if (ev & DO_EV_FAULT) {
            s_img.do_faults[i]++;
            ESP_LOGW(TAG, "DO%d quá tải / quá nhiệt: khóa, chờ lệnh reset", i + 1);
        }

        /* failsafe: chỉ áp cho kênh mà lệnh gần nhất đến từ MQTT */
        if (!s_fs_hold[i] && s_img.do_src[i] == FIO_SRC_MQTT && s_do[i].state == DO_STATE_ON
            && now - s_link_alive_ms > s_fs_timeout_ms) {
            do_fsm_command(&s_do[i], false);
            s_img.do_src[i] = FIO_SRC_FAILSAFE;
            ESP_LOGW(TAG, "DO%d failsafe: mất broker quá %lld s, tắt", i + 1, s_fs_timeout_ms / 1000);
            push_event(FIO_EV_DO, (fio_pt_t)(FIO_PT_DO1 + i), false, FIO_ST_OK, FIO_SRC_FAILSAFE);
        }
        do_apply(i);
    }

    xSemaphoreGive(s_lock);
}

void app_fio_ai_step(void) {
    fio_ai_sample_t smp;

    /* giữ khóa cả lúc nói chuyện với ADS1115 (vài trăm µs) để lệnh hiệu chuẩn không chen giữa một mẫu */
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool got = fio_ai_step(&smp);
    s_img.ads_ok = fio_ai_ads_ok();
    s_img.ai_rdy_timeout = fio_ai_rdy_timeouts();
    if (got) {
        fio_pt_t pt = (fio_pt_t)(FIO_PT_AI1 + smp.ch);
        if (smp.comm_err) {
            s_img.ai_comm_err[smp.ch]++;
            set_point(pt, 0.0f, false, FIO_ST_COMM_ERROR);
        }
        else {
            static const fio_status_t map[] = {
                [LOOP_ST_OK] = FIO_ST_OK, [LOOP_ST_OPEN_WIRE] = FIO_ST_OPEN_WIRE,
                [LOOP_ST_UNDER_RANGE] = FIO_ST_UNDER_RANGE, [LOOP_ST_OVER_RANGE] = FIO_ST_OVER_RANGE,
                [LOOP_ST_SHORT] = FIO_ST_SHORT,
            };
            s_img.ai_raw[smp.ch] = smp.raw;
            s_img.ai_ma_uncal[smp.ch] = smp.ma_uncal;
            s_img.ai_samples[smp.ch]++;
            set_point(pt, smp.ma, true, map[smp.st]);
        }
    }
    xSemaphoreGive(s_lock);
}

/*****************************************************************************
 * lệnh DO: chỗ duy nhất đổi DO từ bên ngoài
 *****************************************************************************/
fio_cmd_res_t app_fio_do_command(int ch, fio_do_op_t op, fio_src_t src) {
    if (ch < 1 || ch > BTS5210_CH_COUNT) {
        return FIO_CMD_BAD_CH;
    }
    int i = ch - 1;

    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool was_on = do_fsm_output(&s_do[i]);
    do_res_t r = (op == FIO_DO_RESET) ? do_fsm_reset(&s_do[i]) : do_fsm_command(&s_do[i], op == FIO_DO_ON);

    if (r == DO_RES_OK) {
        s_img.do_src[i] = src;
        if (src == FIO_SRC_MQTT) {
            s_link_alive_ms = sys_uptime_ms();      /* lệnh vừa tới: broker đang sống */
        }
    }
    do_apply(i);

    bool on = do_fsm_output(&s_do[i]);
    if (on != was_on) {
        push_event(FIO_EV_DO, (fio_pt_t)(FIO_PT_DO1 + i), on, s_img.pt[FIO_PT_DO1 + i].st, src);
    }
    bool readback_ok = (bts5210_get_cmd((bts5210_ch_t)i) == on);
    xSemaphoreGive(s_lock);

    if (!readback_ok) {
        return FIO_CMD_READBACK;
    }
    switch (r) {
    case DO_RES_OK:       return FIO_CMD_OK;
    case DO_RES_LOCKED:   return FIO_CMD_LOCKED;
    default:              return FIO_CMD_NOCHANGE;
    }
}

void app_fio_link_alive(void) {
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_link_alive_ms = sys_uptime_ms();
    xSemaphoreGive(s_lock);
}

/*****************************************************************************
 * đọc
 *****************************************************************************/
void app_fio_get_image(fio_image_t* out) {
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *out = s_img;
    xSemaphoreGive(s_lock);
}

bool app_fio_event_get(fio_event_t* e) {
    return (s_evq != NULL) && (xQueueReceive(s_evq, e, 0) == pdTRUE);
}

bool app_fio_any_fault(void) {
    xSemaphoreTake(s_lock, portMAX_DELAY);
    bool f = false;
    for (int i = 0; i < FIO_PT_COUNT; i++) {
        fio_status_t st = s_img.pt[i].st;
        f = f || (st != FIO_ST_OK && st != FIO_ST_NOT_READY);
    }
    xSemaphoreGive(s_lock);
    return f;
}

esp_err_t app_fio_ai_cal_point(int ch, bool hi, float ref_ma) {
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = fio_ai_cal_point((uint8_t)(ch - 1), hi, ref_ma);
    xSemaphoreGive(s_lock);
    return err;
}

esp_err_t app_fio_ai_cal_reset(int ch) {
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = fio_ai_cal_reset((uint8_t)(ch - 1));
    xSemaphoreGive(s_lock);
    return err;
}

void app_fio_ai_cal_get(int ch, float* gain, float* offset) {
    fio_ai_cal_get((uint8_t)(ch - 1), gain, offset);
}
