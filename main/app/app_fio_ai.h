/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  AI 4-20 mA: vòng đọc ADS1115 không chặn (mỗi nhịp 10 ms một bước), lọc, NE43, hiệu chuẩn
 ******************************************************************************
**/

#ifndef __APP_FIO_AI_H__
#define __APP_FIO_AI_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "loop_4_20.h"

/* Module nội bộ của app_fio: chỉ app_fio.c gọi (dưới mutex của app_fio). */

typedef struct {
    uint8_t ch;                 /* 0 hoặc 1 */
    bool comm_err;              /* true: không đọc được, các trường số không dùng */
    int16_t raw;
    float ma_uncal;             /* đã lọc, chưa hiệu chuẩn */
    float ma;                   /* đã hiệu chuẩn */
    loop_status_t st;
} fio_ai_sample_t;

/* filt_n: số mẫu trung bình trượt (mỗi kênh một mẫu mỗi 20 ms) */
extern void fio_ai_init(uint8_t filt_n);

/* Một bước, gọi mỗi 10 ms. Trả true khi có mẫu mới cho một kênh (ghi vào *out). */
extern bool fio_ai_step(fio_ai_sample_t* out);

extern bool fio_ai_ads_ok(void);
extern uint32_t fio_ai_rdy_timeouts(void);

/* hiệu chuẩn (lưu NVS namespace "fio", khóa ai<n>_gain / ai<n>_off) */
extern esp_err_t fio_ai_cal_point(uint8_t ch, bool hi, float ref_ma);
extern esp_err_t fio_ai_cal_reset(uint8_t ch);
extern void fio_ai_cal_get(uint8_t ch, float* gain, float* offset);

#ifdef __cplusplus
}
#endif

#endif /* __APP_FIO_AI_H__ */
