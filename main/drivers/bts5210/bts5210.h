/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  BTS5210G (Infineon) - high-side switch 2 kênh, chân IN và ST
 ******************************************************************************
**/

#ifndef __BTS5210_H__
#define __BTS5210_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

typedef enum {
    BTS5210_CH1 = 0,
    BTS5210_CH2,
    BTS5210_CH_COUNT,
} bts5210_ch_t;

/* Đọc ST theo truth table datasheet BTS5210G Rev 1.3 (trang 9).
 * ST chỉ đúng sau thời gian trễ: <= 20 us sau sườn lên của IN,
 * <= 500 us sau sườn xuống (hở tải). Gọi bts5210_diag() sau ít nhất 1 ms. */
typedef enum {
    BTS5210_DIAG_OK = 0,        /* ST = 1 */
    BTS5210_DIAG_OVERLOAD,      /* IN = 1, ST = 0: quá nhiệt / chập tải */
    BTS5210_DIAG_OPEN_LOAD,     /* IN = 0, ST = 0: hở tải, chỉ đúng khi OUT được kéo lên Vbb */
    BTS5210_DIAG_INVALID,       /* sai kênh */
} bts5210_diag_t;

extern void bts5210_set(bts5210_ch_t ch, bool on);

/* lệnh hiện tại (mức đọc lại tại chân IN) */
extern bool bts5210_get_cmd(bts5210_ch_t ch);

/* mức thô chân ST, -1 nếu sai kênh */
extern int bts5210_st_level(bts5210_ch_t ch);

extern bts5210_diag_t bts5210_diag(bts5210_ch_t ch);
extern const char* bts5210_diag_str(bts5210_diag_t diag);

#ifdef __cplusplus
}
#endif

#endif /* __BTS5210_H__ */
