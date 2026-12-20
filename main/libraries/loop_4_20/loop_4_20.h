/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  vòng 4-20 mA: quy đổi số đo ADC ra mA, hiệu chuẩn 2 điểm, lọc, trạng thái NAMUR NE43
 ******************************************************************************
**/

#ifndef __LOOP_4_20_H__
#define __LOOP_4_20_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/* thư viện thuần C: không include header nào của ESP-IDF (docs/ARCHITECTURE.md mục 4) */

/* Ngưỡng NAMUR NE43 (docs/ARCHITECTURE.md mục 7.1) [RECOMMENDATION]:
 *   < 3.6 mA OPEN_WIRE | 3.6..3.8 UNDER | 3.8..20.5 OK | 20.5..21.0 OVER | > 21.0 SHORT */
#define LOOP_MA_OPEN_WIRE               (3.6f)
#define LOOP_MA_UNDER                   (3.8f)
#define LOOP_MA_OVER                    (20.5f)
#define LOOP_MA_SHORT                   (21.0f)
#define LOOP_HYST_MA                    (0.05f)     /* trễ để trạng thái không nhảy qua lại ở ngưỡng */

#define LOOP_AVG_MAX                    (8)

typedef enum {
    LOOP_ST_OK = 0,
    LOOP_ST_OPEN_WIRE,          /* đứt dây / transmitter mất nguồn */
    LOOP_ST_UNDER_RANGE,
    LOOP_ST_OVER_RANGE,
    LOOP_ST_SHORT,              /* chập / transmitter báo lỗi mức cao */
} loop_status_t;

/* hiệu chuẩn tuyến tính: mA_đúng = gain * mA_đo + offset */
typedef struct {
    float gain;
    float offset;
} loop_cal_t;

/* trung bình trượt n mẫu (1..LOOP_AVG_MAX) */
typedef struct {
    float buf[LOOP_AVG_MAX];
    float sum;
    uint8_t n;
    uint8_t idx;
    uint8_t count;
} loop_avg_t;

/* Số đo ADC có dấu (16 bit) -> mA. fsr_mv: nửa dải đo (vd 4096 cho ±4.096 V), shunt_ohm: điện trở shunt.
 * mV = raw * fsr_mv / 32768; mA = mV / ohm. */
extern float loop_raw_to_ma(int16_t raw, float fsr_mv, float shunt_ohm);

extern float loop_apply_cal(float ma, const loop_cal_t* cal);

/* Tính hiệu chuẩn từ 2 điểm: meas_* là mA đọc được (chưa hiệu chuẩn), ref_* là mA thật từ nguồn chuẩn.
 * Từ chối (trả false) nếu hai điểm gần nhau hơn 4 mA hoặc gain lệch quá ±20 % (nhiều khả năng đo nhầm). */
extern bool loop_cal_from_points(float meas_lo, float ref_lo, float meas_hi, float ref_hi, loop_cal_t* out);

/* Phân loại theo NE43, có trễ: nếu mA còn nằm trong vùng của trạng thái cũ khi nới thêm LOOP_HYST_MA
 * thì giữ trạng thái cũ. */
extern loop_status_t loop_classify(float ma, loop_status_t prev);

extern const char* loop_status_str(loop_status_t st);

extern void loop_avg_init(loop_avg_t* a, uint8_t n);
/* đưa một mẫu, trả trung bình của các mẫu đang có (tối đa n mẫu gần nhất) */
extern float loop_avg_push(loop_avg_t* a, float x);
extern void loop_avg_reset(loop_avg_t* a);

#ifdef __cplusplus
}
#endif

#endif /* __LOOP_4_20_H__ */
