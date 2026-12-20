/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  máy trạng thái một kênh DO (high-side switch có chân ST): OFF / ON / FAULT tự khóa
 ******************************************************************************
**/

#ifndef __DO_FSM_H__
#define __DO_FSM_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/* thư viện thuần C: không include header nào của ESP-IDF (docs/ARCHITECTURE.md mục 4) */

/*
 *            command ON                   ST báo lỗi >= need mẫu liên tiếp
 *   OFF  ----------------->  ON  ------------------------------------------>  FAULT (tự khóa, ngõ ra = 0)
 *    ^   <-----------------  |                                                  |
 *    |       command OFF                                                        |
 *    +------------------------------------ reset ------------------------------+
 *
 * Ở OFF: ST báo lỗi >= need mẫu và bật open_load_detect -> cờ open_load (cảnh báo, không khóa).
 * Ý nghĩa ST theo truth table BTS5210G Rev 1.3 (docs/ARCHITECTURE.md mục 7.3).
 */

typedef enum {
    DO_STATE_OFF = 0,
    DO_STATE_ON,
    DO_STATE_FAULT,
} do_state_t;

typedef enum {
    DO_RES_OK = 0,              /* đã đổi trạng thái */
    DO_RES_NOCHANGE,            /* đã ở trạng thái đó */
    DO_RES_LOCKED,              /* đang FAULT: phải reset trước khi bật */
} do_res_t;

/* bit sự kiện do do_fsm_update() trả về */
#define DO_EV_FAULT                     (0x01)  /* vừa vào FAULT */
#define DO_EV_OPEN_LOAD_SET             (0x02)
#define DO_EV_OPEN_LOAD_CLR             (0x04)

typedef struct {
    do_state_t state;
    bool open_load;
    bool open_load_detect;
    uint8_t need;               /* số mẫu ST lỗi liên tiếp để công nhận */
    uint8_t fault_cnt;
    uint8_t ol_cnt;
} do_fsm_t;

extern void do_fsm_init(do_fsm_t* f, uint8_t need, bool open_load_detect);

/* lệnh bật / tắt. Bật khi đang FAULT bị từ chối (DO_RES_LOCKED); tắt khi đang FAULT trả NOCHANGE. */
extern do_res_t do_fsm_command(do_fsm_t* f, bool on);

/* xóa khóa lỗi: FAULT -> OFF. Trạng thái khác trả NOCHANGE. */
extern do_res_t do_fsm_reset(do_fsm_t* f);

/* đưa một mẫu chân ST (st_fault = true khi ST ở mức báo lỗi). Trả tổ hợp bit DO_EV_*. */
extern uint8_t do_fsm_update(do_fsm_t* f, bool st_fault);

/* mức cần đặt ra chân IN: true chỉ khi ON */
extern bool do_fsm_output(const do_fsm_t* f);

extern const char* do_state_str(do_state_t s);

#ifdef __cplusplus
}
#endif

#endif /* __DO_FSM_H__ */
