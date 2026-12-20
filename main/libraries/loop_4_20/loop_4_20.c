/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  vòng 4-20 mA: quy đổi số đo ADC ra mA, hiệu chuẩn 2 điểm, lọc, trạng thái NAMUR NE43
 ******************************************************************************
**/

#include "loop_4_20.h"

#include <string.h>

float loop_raw_to_ma(int16_t raw, float fsr_mv, float shunt_ohm) {
    float mv = (float)raw * fsr_mv / 32768.0f;
    return mv / shunt_ohm;
}

float loop_apply_cal(float ma, const loop_cal_t* cal) {
    return cal->gain * ma + cal->offset;
}

bool loop_cal_from_points(float meas_lo, float ref_lo, float meas_hi, float ref_hi, loop_cal_t* out) {
    float dm = meas_hi - meas_lo;
    float dr = ref_hi - ref_lo;

    if (dm < 4.0f || dr < 4.0f) {
        return false;
    }

    float gain = dr / dm;
    if (gain < 0.8f || gain > 1.2f) {
        return false;
    }

    out->gain = gain;
    out->offset = ref_lo - gain * meas_lo;
    return true;
}

/* phân loại thô, không trễ */
static loop_status_t classify_raw(float ma) {
    if (ma < LOOP_MA_OPEN_WIRE) {
        return LOOP_ST_OPEN_WIRE;
    }
    if (ma < LOOP_MA_UNDER) {
        return LOOP_ST_UNDER_RANGE;
    }
    if (ma <= LOOP_MA_OVER) {
        return LOOP_ST_OK;
    }
    if (ma <= LOOP_MA_SHORT) {
        return LOOP_ST_OVER_RANGE;
    }
    return LOOP_ST_SHORT;
}

loop_status_t loop_classify(float ma, loop_status_t prev) {
    loop_status_t now = classify_raw(ma);
    if (now == prev) {
        return now;
    }

    /* vừa qua ngưỡng: nếu lùi lại LOOP_HYST_MA vẫn thuộc trạng thái cũ thì chưa đổi */
    if (classify_raw(ma - LOOP_HYST_MA) == prev || classify_raw(ma + LOOP_HYST_MA) == prev) {
        return prev;
    }
    return now;
}

const char* loop_status_str(loop_status_t st) {
    switch (st) {
    case LOOP_ST_OK:            return "OK";
    case LOOP_ST_OPEN_WIRE:     return "OPEN_WIRE";
    case LOOP_ST_UNDER_RANGE:   return "UNDER_RANGE";
    case LOOP_ST_OVER_RANGE:    return "OVER_RANGE";
    case LOOP_ST_SHORT:         return "SHORT";
    default:                    return "?";
    }
}

void loop_avg_init(loop_avg_t* a, uint8_t n) {
    memset(a, 0, sizeof(*a));
    a->n = (n < 1) ? 1 : (n > LOOP_AVG_MAX) ? LOOP_AVG_MAX : n;
}

void loop_avg_reset(loop_avg_t* a) {
    loop_avg_init(a, a->n);
}

float loop_avg_push(loop_avg_t* a, float x) {
    if (a->count == a->n) {
        a->sum -= a->buf[a->idx];
    }
    else {
        a->count++;
    }

    a->buf[a->idx] = x;
    a->sum += x;
    a->idx = (uint8_t)((a->idx + 1) % a->n);

    return a->sum / (float)a->count;
}
