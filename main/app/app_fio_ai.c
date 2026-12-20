/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  AI 4-20 mA: vòng đọc ADS1115 không chặn (mỗi nhịp 10 ms một bước), lọc, NE43, hiệu chuẩn
 ******************************************************************************
**/

#include "app_fio_ai.h"

#include <stdio.h>
#include <stdlib.h>

#include "esp_log.h"

#include "ads1115.h"
#include "app_cfg.h"
#include "io_cfg.h"

static const char* TAG = "fio_ai";

/*
 * Mỗi nhịp 10 ms:  [đọc kết quả kênh hiện tại] -> [bắt đầu chuyển đổi kênh kia]
 * Ở 128 SPS một lần chuyển đổi mất ~7.8 ms (< 10 ms) nên thường xong trước nhịp sau; mỗi kênh có mẫu mới mỗi 20 ms.
 * Không chờ trong hàm nào: task_fio vẫn quét DI / DO đều 10 ms.
 * Shunt 100 Ω (R5, R6), dải ±4.096 V: 1 LSB = 125 µV = 1.25 µA (D-FW07).
 */
#define AI_SHUNT_OHM                    (100.0f)
#define AI_PGA                          (ADS1115_PGA_4096MV)
#define AI_DR                           (ADS1115_DR_128SPS)
#define AI_WAIT_CHECK_OS                (2)     /* sau từng này nhịp mà RDY chưa xuống thì hỏi bit OS */
#define AI_WAIT_GIVE_UP                 (5)     /* quá từng này nhịp: coi là lỗi */
#define AI_FAIL_REPORT                  (3)     /* lỗi liên tiếp từng này lần thì báo COMM_ERROR */
#define AI_FAIL_REINIT                  (10)    /* lỗi liên tiếp từng này lần thì khởi tạo lại ADS1115 */
#define AI_RETRY_TICKS                  (500)   /* ADS1115 vắng mặt: thử lại mỗi 5 s */

static const ads1115_mux_t s_mux[2] = { ADS1115_MUX_AIN0_AIN1, ADS1115_MUX_AIN2_AIN3 };

typedef enum { AI_IDLE = 0, AI_WAIT } ai_phase_t;

static struct {
    bool ads_ok;
    ai_phase_t phase;
    uint8_t ch;
    uint8_t waited;
    uint32_t retry_wait;
    uint32_t rdy_timeouts;
    uint8_t fail[2];
    loop_avg_t avg[2];
    loop_cal_t cal[2];
    loop_status_t st[2];
    float last_uncal[2];
    float cal_lo_meas[2], cal_lo_ref[2];
    bool cal_lo_set[2];
} s;

/*****************************************************************************
 * hiệu chuẩn (NVS)
 *****************************************************************************/
static void cal_key(char* out, size_t size, uint8_t ch, const char* what) {
    snprintf(out, size, "ai%u_%s", (unsigned)(ch + 1), what);
}

static void cal_load(uint8_t ch) {
    char key[16];
    char val[24];
    cal_key(key, sizeof(key), ch, "gain");
    app_cfg_get_str(APP_CFG_NS_FIO, key, val, sizeof(val), "1");
    s.cal[ch].gain = strtof(val, NULL);
    cal_key(key, sizeof(key), ch, "off");
    app_cfg_get_str(APP_CFG_NS_FIO, key, val, sizeof(val), "0");
    s.cal[ch].offset = strtof(val, NULL);

    /* NVS hỏng hoặc gõ tay sai: quay về không hiệu chuẩn */
    if (s.cal[ch].gain < 0.8f || s.cal[ch].gain > 1.2f) {
        s.cal[ch] = (loop_cal_t){ 1.0f, 0.0f };
    }
}

static esp_err_t cal_save(uint8_t ch) {
    char key[16];
    char val[24];
    cal_key(key, sizeof(key), ch, "gain");
    snprintf(val, sizeof(val), "%.6f", (double)s.cal[ch].gain);
    esp_err_t err = app_cfg_set_str(APP_CFG_NS_FIO, key, val);
    if (err == ESP_OK) {
        cal_key(key, sizeof(key), ch, "off");
        snprintf(val, sizeof(val), "%.6f", (double)s.cal[ch].offset);
        err = app_cfg_set_str(APP_CFG_NS_FIO, key, val);
    }
    return err;
}

esp_err_t fio_ai_cal_point(uint8_t ch, bool hi, float ref_ma) {
    if (ch > 1 || s.avg[ch].count == 0) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!hi) {
        s.cal_lo_meas[ch] = s.last_uncal[ch];
        s.cal_lo_ref[ch] = ref_ma;
        s.cal_lo_set[ch] = true;
        return ESP_OK;
    }
    if (!s.cal_lo_set[ch]) {
        return ESP_ERR_INVALID_STATE;
    }

    loop_cal_t c;
    if (!loop_cal_from_points(s.cal_lo_meas[ch], s.cal_lo_ref[ch], s.last_uncal[ch], ref_ma, &c)) {
        return ESP_ERR_INVALID_ARG;
    }
    s.cal[ch] = c;
    s.cal_lo_set[ch] = false;
    return cal_save(ch);
}

esp_err_t fio_ai_cal_reset(uint8_t ch) {
    if (ch > 1) {
        return ESP_ERR_INVALID_ARG;
    }
    s.cal[ch] = (loop_cal_t){ 1.0f, 0.0f };
    s.cal_lo_set[ch] = false;
    return cal_save(ch);
}

void fio_ai_cal_get(uint8_t ch, float* gain, float* offset) {
    *gain = s.cal[ch & 1].gain;
    *offset = s.cal[ch & 1].offset;
}

/*****************************************************************************
 * vòng đọc
 *****************************************************************************/
void fio_ai_init(uint8_t filt_n) {
    for (uint8_t ch = 0; ch < 2; ch++) {
        loop_avg_init(&s.avg[ch], filt_n);
        s.st[ch] = LOOP_ST_OK;
        cal_load(ch);
    }
    s.phase = AI_IDLE;
    s.retry_wait = 0;          /* thử ADS1115 ngay nhịp đầu */
}

bool fio_ai_ads_ok(void) {
    return s.ads_ok;
}

uint32_t fio_ai_rdy_timeouts(void) {
    return s.rdy_timeouts;
}

/* probe trước để lần thử lại khi vắng ADS1115 không in lỗi I2C liên tục */
static bool ads_try_init(void) {
    i2c_master_bus_handle_t bus = io_i2c_bus();
    if (bus == NULL || i2c_master_probe(bus, I2C_ADDR_ADS1115, 20) != ESP_OK) {
        return false;
    }
    if (ads1115_init(bus, I2C_ADDR_ADS1115) != ESP_OK) {
        return false;
    }
    ESP_LOGI(TAG, "ADS1115 0x%02X OK", I2C_ADDR_ADS1115);
    return true;
}

/* ghi một lần lỗi cho kênh hiện tại; trả true khi đủ số lần để báo COMM_ERROR */
static bool on_fail(fio_ai_sample_t* out) {
    uint8_t ch = s.ch;
    s.phase = AI_IDLE;
    s.ch ^= 1;

    if (s.fail[ch] < 255) {
        s.fail[ch]++;
    }
    if (s.fail[ch] >= AI_FAIL_REINIT) {
        ESP_LOGW(TAG, "ADS1115 không trả lời, khởi tạo lại");
        s.ads_ok = false;
        s.retry_wait = 0;
    }
    if (s.fail[ch] < AI_FAIL_REPORT) {
        return false;
    }
    *out = (fio_ai_sample_t){ .ch = ch, .comm_err = true };
    loop_avg_reset(&s.avg[ch]);
    return true;
}

static void make_sample(int16_t raw, fio_ai_sample_t* out) {
    uint8_t ch = s.ch;
    float ma_now = loop_raw_to_ma(raw, ads1115_fsr_mv(AI_PGA), AI_SHUNT_OHM);
    float uncal = loop_avg_push(&s.avg[ch], ma_now);
    float ma = loop_apply_cal(uncal, &s.cal[ch]);

    s.last_uncal[ch] = uncal;
    s.st[ch] = loop_classify(ma, s.st[ch]);
    s.fail[ch] = 0;

    *out = (fio_ai_sample_t){ .ch = ch, .comm_err = false, .raw = raw, .ma_uncal = uncal, .ma = ma, .st = s.st[ch] };
}

bool fio_ai_step(fio_ai_sample_t* out) {
    if (!s.ads_ok) {
        if (s.retry_wait > 0) {
            s.retry_wait--;
            return false;
        }
        s.retry_wait = AI_RETRY_TICKS;
        s.ads_ok = ads_try_init();
        if (!s.ads_ok) {
            /* báo COMM_ERROR cho cả hai kênh, mỗi lần thử một kênh */
            *out = (fio_ai_sample_t){ .ch = s.ch, .comm_err = true };
            s.ch ^= 1;
            return true;
        }
        s.phase = AI_IDLE;
    }

    bool produced = false;

    if (s.phase == AI_WAIT) {
        s.waited++;
        bool done = ads1115_rdy_pin();
        if (!done && s.waited >= AI_WAIT_CHECK_OS) {
            bool busy = true;
            if (ads1115_busy(&busy) != ESP_OK) {
                return on_fail(out);
            }
            if (!busy) {
                done = true;
                s.rdy_timeouts++;           /* đã xong mà chân RDY không báo: kiểm R28 / dây RDY */
            }
        }
        if (!done) {
            return (s.waited >= AI_WAIT_GIVE_UP) ? on_fail(out) : false;
        }

        int16_t raw = 0;
        if (ads1115_read(&raw) != ESP_OK) {
            return on_fail(out);
        }
        make_sample(raw, out);
        produced = true;
        s.ch ^= 1;
        s.phase = AI_IDLE;
    }

    /* bắt đầu kênh tiếp theo ngay trong nhịp này */
    if (ads1115_start(s_mux[s.ch], AI_PGA, AI_DR) != ESP_OK) {
        return produced ? true : on_fail(out);
    }
    s.phase = AI_WAIT;
    s.waited = 0;
    return produced;
}
