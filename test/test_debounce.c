#include <stdio.h>
#include "debounce.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
int main(void) {
    debounce_t d; debounce_init(&d, 2);
    CHECK(!debounce_update(&d, false));            /* mẫu đầu: công nhận, không phải "đổi" */
    CHECK(!debounce_update(&d, true));             /* 1 mẫu: chưa đủ */
    CHECK(debounce_update(&d, true));              /* 2 mẫu liên tiếp: đổi */
    CHECK(debounce_value(&d) == true);
    CHECK(!debounce_update(&d, true));             /* giữ nguyên: không báo lại */
    CHECK(!debounce_update(&d, false));            /* nhiễu 1 mẫu */
    CHECK(!debounce_update(&d, true));             /* về lại: hủy */
    CHECK(!debounce_update(&d, false));
    CHECK(debounce_update(&d, false));             /* đủ 2: đổi về false */
    CHECK(debounce_value(&d) == false);
    CHECK(debounce_force(&d, true) == true);       /* ép: có đổi */
    CHECK(debounce_force(&d, true) == false);      /* ép lại cùng giá trị */
    CHECK(!debounce_update(&d, true));
    debounce_t e; debounce_init(&e, 1);
    CHECK(!debounce_update(&e, false));
    CHECK(debounce_update(&e, true));              /* need = 1: đổi ngay */
    printf(fails ? "CO LOI\n" : "debounce: tat ca test dat\n");
    return fails;
}
