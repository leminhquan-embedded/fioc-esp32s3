/* Test PC cho main/libraries/loop_4_20 (không cần board).
 * gcc -Imain/libraries/loop_4_20 test/test_loop_4_20.c main/libraries/loop_4_20/loop_4_20.c -o tl.exe */
#include <math.h>
#include <stdio.h>

#include "loop_4_20.h"

static int s_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL dòng %d: %s\n", __LINE__, #c); s_fail++; } } while (0)
#define NEAR(a, b, e) (fabsf((float)(a) - (float)(b)) <= (e))

int main(void) {
    /* ADS1115 ±4.096 V, shunt 100 Ω: 1 LSB = 0.125 mV = 1.25 µA */
    CHECK(NEAR(loop_raw_to_ma(3200, 4096.0f, 100.0f), 4.0f, 1e-4f));      /* 400 mV */
    CHECK(NEAR(loop_raw_to_ma(16000, 4096.0f, 100.0f), 20.0f, 1e-4f));    /* 2000 mV */
    CHECK(NEAR(loop_raw_to_ma(0, 4096.0f, 100.0f), 0.0f, 1e-6f));
    CHECK(loop_raw_to_ma(-100, 4096.0f, 100.0f) < 0.0f);

    /* hiệu chuẩn 2 điểm: đo 4.05 / 19.90 khi nguồn chuẩn 4.00 / 20.00 */
    loop_cal_t cal;
    CHECK(loop_cal_from_points(4.05f, 4.0f, 19.90f, 20.0f, &cal));
    CHECK(NEAR(loop_apply_cal(4.05f, &cal), 4.0f, 1e-4f));
    CHECK(NEAR(loop_apply_cal(19.90f, &cal), 20.0f, 1e-4f));
    CHECK(!loop_cal_from_points(4.0f, 4.0f, 5.0f, 20.0f, &cal));          /* gain 16: đo nhầm */
    CHECK(!loop_cal_from_points(4.0f, 4.0f, 4.5f, 4.5f, &cal));           /* 2 điểm quá gần */
    loop_cal_t unity = { 1.0f, 0.0f };
    CHECK(NEAR(loop_apply_cal(12.0f, &unity), 12.0f, 1e-6f));

    /* NE43 */
    CHECK(loop_classify(0.0f, LOOP_ST_OK) == LOOP_ST_OPEN_WIRE);
    CHECK(loop_classify(3.7f, LOOP_ST_OPEN_WIRE) == LOOP_ST_UNDER_RANGE);
    CHECK(loop_classify(12.0f, LOOP_ST_OPEN_WIRE) == LOOP_ST_OK);
    CHECK(loop_classify(20.7f, LOOP_ST_OK) == LOOP_ST_OVER_RANGE);
    CHECK(loop_classify(22.0f, LOOP_ST_OK) == LOOP_ST_SHORT);
    /* trễ: 20.52 vừa qua 20.5 nhưng trong 0.05 mA -> giữ OK; 20.60 thì sang OVER */
    CHECK(loop_classify(20.52f, LOOP_ST_OK) == LOOP_ST_OK);
    CHECK(loop_classify(20.60f, LOOP_ST_OK) == LOOP_ST_OVER_RANGE);
    /* từ OVER về: 20.48 vẫn OVER (trễ), 20.40 về OK */
    CHECK(loop_classify(20.48f, LOOP_ST_OVER_RANGE) == LOOP_ST_OVER_RANGE);
    CHECK(loop_classify(20.40f, LOOP_ST_OVER_RANGE) == LOOP_ST_OK);
    /* nhảy xa qua nhiều vùng thì đổi ngay */
    CHECK(loop_classify(1.0f, LOOP_ST_SHORT) == LOOP_ST_OPEN_WIRE);

    /* trung bình trượt */
    loop_avg_t a;
    loop_avg_init(&a, 4);
    CHECK(NEAR(loop_avg_push(&a, 4.0f), 4.0f, 1e-6f));
    CHECK(NEAR(loop_avg_push(&a, 8.0f), 6.0f, 1e-6f));
    loop_avg_push(&a, 8.0f);
    loop_avg_push(&a, 8.0f);
    CHECK(NEAR(loop_avg_push(&a, 8.0f), 8.0f, 1e-6f));                   /* mẫu 4.0 đã ra khỏi cửa sổ */
    loop_avg_init(&a, 20);
    CHECK(a.n == LOOP_AVG_MAX);

    if (s_fail == 0) {
        printf("loop_4_20: tat ca test dat\n");
    }
    return s_fail;
}
