/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  máy trạng thái một kênh DO (high-side switch có chân ST): OFF / ON / FAULT tự khóa
 ******************************************************************************
**/

#include "do_fsm.h"

#include <string.h>

void do_fsm_init(do_fsm_t* f, uint8_t need, bool open_load_detect) {
    memset(f, 0, sizeof(*f));
    f->state = DO_STATE_OFF;
    f->need = (need < 1) ? 1 : need;
    f->open_load_detect = open_load_detect;
}

do_res_t do_fsm_command(do_fsm_t* f, bool on) {
    if (f->state == DO_STATE_FAULT) {
        return on ? DO_RES_LOCKED : DO_RES_NOCHANGE;
    }

    do_state_t next = on ? DO_STATE_ON : DO_STATE_OFF;
    if (next == f->state) {
        return DO_RES_NOCHANGE;
    }

    /* đổi trạng thái thì đếm lại từ đầu: ST cần vài chục µs mới phản ánh trạng thái mới */
    f->state = next;
    f->fault_cnt = 0;
    f->ol_cnt = 0;
    return DO_RES_OK;
}

do_res_t do_fsm_reset(do_fsm_t* f) {
    if (f->state != DO_STATE_FAULT) {
        return DO_RES_NOCHANGE;
    }
    f->state = DO_STATE_OFF;
    f->fault_cnt = 0;
    f->ol_cnt = 0;
    return DO_RES_OK;
}

uint8_t do_fsm_update(do_fsm_t* f, bool st_fault) {
    uint8_t ev = 0;

    switch (f->state) {
    case DO_STATE_ON:
        /* IN = 1, ST = 0: quá nhiệt / quá tải */
        f->fault_cnt = st_fault ? (uint8_t)(f->fault_cnt + 1) : 0;
        if (f->fault_cnt >= f->need) {
            f->state = DO_STATE_FAULT;
            f->fault_cnt = 0;
            ev |= DO_EV_FAULT;
        }
        /* hở tải khi ON không được BTS5210G báo: giữ nguyên cờ cũ cho tới khi tắt lại */
        break;

    case DO_STATE_OFF:
        /* IN = 0, ST = 0: hở tải (chỉ đúng khi OUT có điện trở kéo lên Vbb) */
        if (!f->open_load_detect) {
            if (f->open_load) {
                f->open_load = false;
                ev |= DO_EV_OPEN_LOAD_CLR;
            }
            break;
        }
        if (st_fault) {
            if (f->ol_cnt < f->need) {
                f->ol_cnt++;
            }
            if (f->ol_cnt >= f->need && !f->open_load) {
                f->open_load = true;
                ev |= DO_EV_OPEN_LOAD_SET;
            }
        }
        else {
            f->ol_cnt = 0;
            if (f->open_load) {
                f->open_load = false;
                ev |= DO_EV_OPEN_LOAD_CLR;
            }
        }
        break;

    case DO_STATE_FAULT:
    default:
        /* ngõ ra đã về 0; chờ lệnh reset */
        break;
    }

    return ev;
}

bool do_fsm_output(const do_fsm_t* f) {
    return f->state == DO_STATE_ON;
}

const char* do_state_str(do_state_t s) {
    switch (s) {
    case DO_STATE_OFF:      return "OFF";
    case DO_STATE_ON:       return "ON";
    case DO_STATE_FAULT:    return "FAULT";
    default:                return "?";
    }
}
