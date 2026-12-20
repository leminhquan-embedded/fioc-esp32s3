/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  BTS5210G (Infineon) - high-side switch 2 kênh, chân IN và ST
 ******************************************************************************
**/

#include "bts5210.h"

#include "io_cfg.h"

/* chân đã được io_init() cấu hình: CTRL là INPUT_OUTPUT (mức 0), ST là INPUT */
static const gpio_num_t s_ctrl_pin[BTS5210_CH_COUNT] = {
    [BTS5210_CH1] = DO1_CTRL_IO_PIN,
    [BTS5210_CH2] = DO2_CTRL_IO_PIN,
};

static const gpio_num_t s_st_pin[BTS5210_CH_COUNT] = {
    [BTS5210_CH1] = DO1_ST_IO_PIN,
    [BTS5210_CH2] = DO2_ST_IO_PIN,
};

void bts5210_set(bts5210_ch_t ch, bool on) {
    if (ch >= BTS5210_CH_COUNT) {
        return;
    }
    gpio_set_level(s_ctrl_pin[ch], on ? DO_CTRL_ON_LEVEL : !DO_CTRL_ON_LEVEL);
}

bool bts5210_get_cmd(bts5210_ch_t ch) {
    if (ch >= BTS5210_CH_COUNT) {
        return false;
    }
    return gpio_get_level(s_ctrl_pin[ch]) == DO_CTRL_ON_LEVEL;
}

int bts5210_st_level(bts5210_ch_t ch) {
    if (ch >= BTS5210_CH_COUNT) {
        return -1;
    }
    return gpio_get_level(s_st_pin[ch]);
}

bts5210_diag_t bts5210_diag(bts5210_ch_t ch) {
    if (ch >= BTS5210_CH_COUNT) {
        return BTS5210_DIAG_INVALID;
    }

    if (bts5210_st_level(ch) != DO_ST_FAULT_LEVEL) {
        return BTS5210_DIAG_OK;
    }

    return bts5210_get_cmd(ch) ? BTS5210_DIAG_OVERLOAD : BTS5210_DIAG_OPEN_LOAD;
}

const char* bts5210_diag_str(bts5210_diag_t diag) {
    switch (diag) {
    case BTS5210_DIAG_OK:        return "OK";
    case BTS5210_DIAG_OVERLOAD:  return "OVERLOAD";
    case BTS5210_DIAG_OPEN_LOAD: return "OPEN_LOAD";
    default:                     return "INVALID";
    }
}
