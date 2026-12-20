/* Test PC cho main/libraries/do_fsm (không cần board).
 * gcc -Imain/libraries/do_fsm test/test_do_fsm.c main/libraries/do_fsm/do_fsm.c -o tf.exe */
#include <stdio.h>

#include "do_fsm.h"

static int s_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL dòng %d: %s\n", __LINE__, #c); s_fail++; } } while (0)

int main(void) {
    do_fsm_t f;
    do_fsm_init(&f, 2, false);

    /* khởi động: OFF, ngõ ra 0 */
    CHECK(f.state == DO_STATE_OFF);
    CHECK(!do_fsm_output(&f));

    /* bật / tắt bình thường */
    CHECK(do_fsm_command(&f, true) == DO_RES_OK);
    CHECK(do_fsm_output(&f));
    CHECK(do_fsm_command(&f, true) == DO_RES_NOCHANGE);
    CHECK(do_fsm_update(&f, false) == 0);

    /* nhiễu 1 mẫu ST không làm khóa */
    CHECK(do_fsm_update(&f, true) == 0);
    CHECK(do_fsm_update(&f, false) == 0);
    CHECK(f.state == DO_STATE_ON);

    /* 2 mẫu lỗi liên tiếp khi ON -> FAULT, ngõ ra 0 */
    CHECK(do_fsm_update(&f, true) == 0);
    CHECK(do_fsm_update(&f, true) == DO_EV_FAULT);
    CHECK(f.state == DO_STATE_FAULT);
    CHECK(!do_fsm_output(&f));

    /* đang FAULT: không cho bật, tắt thì không đổi gì, ST tiếp tục lỗi không sinh thêm sự kiện */
    CHECK(do_fsm_command(&f, true) == DO_RES_LOCKED);
    CHECK(do_fsm_command(&f, false) == DO_RES_NOCHANGE);
    CHECK(do_fsm_update(&f, true) == 0);
    CHECK(f.state == DO_STATE_FAULT);

    /* reset -> OFF, bật lại được */
    CHECK(do_fsm_reset(&f) == DO_RES_OK);
    CHECK(f.state == DO_STATE_OFF);
    CHECK(do_fsm_reset(&f) == DO_RES_NOCHANGE);
    CHECK(do_fsm_command(&f, true) == DO_RES_OK);
    CHECK(do_fsm_output(&f));

    /* OFF, open_load_detect tắt: ST lỗi khi OFF bị bỏ qua */
    CHECK(do_fsm_command(&f, false) == DO_RES_OK);
    CHECK(do_fsm_update(&f, true) == 0);
    CHECK(do_fsm_update(&f, true) == 0);
    CHECK(!f.open_load);

    /* OFF, open_load_detect bật: 2 mẫu -> cờ hở tải (không khóa), ST tốt -> xóa cờ */
    do_fsm_init(&f, 2, true);
    CHECK(do_fsm_update(&f, true) == 0);
    CHECK(do_fsm_update(&f, true) == DO_EV_OPEN_LOAD_SET);
    CHECK(f.open_load && f.state == DO_STATE_OFF);
    CHECK(do_fsm_update(&f, true) == 0);
    CHECK(do_fsm_update(&f, false) == DO_EV_OPEN_LOAD_CLR);
    CHECK(!f.open_load);

    /* need = 1 */
    do_fsm_init(&f, 0, false);
    CHECK(f.need == 1);
    do_fsm_command(&f, true);
    CHECK(do_fsm_update(&f, true) == DO_EV_FAULT);

    if (s_fail == 0) {
        printf("do_fsm: tat ca test dat\n");
    }
    return s_fail;
}
