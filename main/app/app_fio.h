/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  Field I/O core: process image (AI, DI, DO), lệnh DO, failsafe, hàng đợi sự kiện
 ******************************************************************************
**/

#ifndef __APP_FIO_H__
#define __APP_FIO_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "do_fsm.h"

/*
 * Ai gọi gì (docs/ARCHITECTURE.md mục 5, 6):
 *   task_fio (10 ms)       app_fio_io_scan(), app_fio_ai_step()    -> ghi process image, đẩy sự kiện
 *   task_cloud             app_fio_get_image(), app_fio_event_get(), app_fio_link_alive()
 *   app_cmd, lệnh console  app_fio_do_command()                    -> chỗ DUY NHẤT điều khiển DO
 * Image và trạng thái FSM được giữ bằng một mutex; bên đọc lấy bản sao nguyên khối.
 */

typedef enum {
    FIO_ST_OK = 0,
    FIO_ST_NOT_READY,           /* chưa có mẫu đầu tiên */
    FIO_ST_UNDER_RANGE,         /* AI 3.6..3.8 mA */
    FIO_ST_OVER_RANGE,          /* AI 20.5..21 mA */
    FIO_ST_OPEN_WIRE,           /* AI < 3.6 mA */
    FIO_ST_SHORT,               /* AI > 21 mA */
    FIO_ST_OVERLOAD,            /* DO: BTS5210G báo quá nhiệt / quá tải, kênh đang khóa */
    FIO_ST_OPEN_LOAD,           /* DO: hở tải khi tắt (chỉ khi bật phát hiện hở tải) */
    FIO_ST_COMM_ERROR,          /* AI: ADS1115 không trả lời */
} fio_status_t;

typedef enum {
    FIO_PT_AI1 = 0,
    FIO_PT_AI2,
    FIO_PT_DI1,
    FIO_PT_DI2,
    FIO_PT_DO1,
    FIO_PT_DO2,
    FIO_PT_COUNT,
} fio_pt_t;

typedef enum {
    FIO_SRC_LOCAL = 0,          /* lệnh console */
    FIO_SRC_MQTT,
    FIO_SRC_FAILSAFE,
} fio_src_t;

typedef struct {
    float v;                    /* mA (AI) hoặc 0/1 (DI, DO) */
    bool has_v;                 /* false: chưa có số hợp lệ (gửi null) */
    fio_status_t st;
    int64_t t_ms;               /* ms từ lúc boot của lần cập nhật gần nhất */
} fio_point_t;

typedef struct {
    fio_point_t pt[FIO_PT_COUNT];

    /* chẩn đoán, cho console */
    int16_t ai_raw[2];
    float ai_ma_uncal[2];       /* mA đã lọc, chưa hiệu chuẩn */
    uint32_t ai_samples[2];
    uint32_t ai_comm_err[2];
    uint32_t ai_rdy_timeout;    /* chân RDY không xuống mà OS báo xong (kiểm R28) */
    bool ads_ok;
    uint32_t di_count[2];       /* số sườn lên (OFF -> ON) từ lúc boot */
    do_state_t do_state[2];
    fio_src_t do_src[2];        /* nguồn lệnh gần nhất */
    uint32_t do_faults[2];
    uint32_t ev_dropped;        /* sự kiện bị bỏ vì hàng đợi đầy */
} fio_image_t;

typedef enum {
    FIO_EV_DI = 0,              /* DI đổi (sau chống dội) */
    FIO_EV_DO,                  /* DO đổi lệnh */
    FIO_EV_STATUS,              /* trạng thái của một điểm đổi (AI theo NE43, DO lỗi / hết lỗi) */
} fio_ev_kind_t;

typedef struct {
    fio_ev_kind_t kind;
    fio_pt_t pt;
    bool on;
    fio_status_t st;
    fio_src_t src;
    int64_t t_ms;
} fio_event_t;

typedef enum {
    FIO_DO_ON = 0,
    FIO_DO_OFF,
    FIO_DO_RESET,               /* xóa khóa lỗi */
} fio_do_op_t;

typedef enum {
    FIO_CMD_OK = 0,
    FIO_CMD_NOCHANGE,
    FIO_CMD_LOCKED,             /* kênh đang khóa lỗi, phải reset */
    FIO_CMD_BAD_CH,
    FIO_CMD_READBACK,           /* đọc lại chân IN khác lệnh */
} fio_cmd_res_t;

/* Gọi một lần trong app_main, trước khi tạo task: đọc cấu hình NVS (namespace "fio"), tạo mutex, hàng đợi. */
extern esp_err_t app_fio_init(void);

/* Gọi mỗi 10 ms từ task_fio */
extern void app_fio_io_scan(void);
extern void app_fio_ai_step(void);

extern fio_cmd_res_t app_fio_do_command(int ch, fio_do_op_t op, fio_src_t src);

/* task_cloud gọi mỗi nhịp khi còn nối broker: dùng cho failsafe DO */
extern void app_fio_link_alive(void);

extern void app_fio_get_image(fio_image_t* out);
extern bool app_fio_event_get(fio_event_t* e);
extern bool app_fio_any_fault(void);

/* hiệu chuẩn 2 điểm AI: ghi điểm thấp / cao với số mA thật của nguồn chuẩn; đủ 2 điểm thì tính và lưu NVS */
extern esp_err_t app_fio_ai_cal_point(int ch, bool hi, float ref_ma);
extern esp_err_t app_fio_ai_cal_reset(int ch);
extern void app_fio_ai_cal_get(int ch, float* gain, float* offset);

extern const char* fio_status_str(fio_status_t st);
extern const char* fio_pt_name(fio_pt_t pt);
extern const char* fio_src_str(fio_src_t src);
extern const char* fio_cmd_res_str(fio_cmd_res_t r);

/* JSON cho MQTT (app_fio_json.c). seq: số thứ tự bản tin data. Trả độ dài, -1 nếu tràn buffer. */
extern int app_fio_pack_data(char* buf, size_t size, const fio_image_t* img, uint32_t seq);
extern int app_fio_pack_event(char* buf, size_t size, const fio_event_t* e);

#ifdef __cplusplus
}
#endif

#endif /* __APP_FIO_H__ */
