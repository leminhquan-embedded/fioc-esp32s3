/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  đọc digital input qua opto PC817 (mức 0 tại chân = ON)
 ******************************************************************************
**/

#include "digital_in.h"

#include "io_cfg.h"

/* chân đã được io_init() cấu hình thành ngõ vào */
static const gpio_num_t s_di_pin[DIGITAL_IN_COUNT] = {
    [DIGITAL_IN_1] = DI1_IO_PIN,
    [DIGITAL_IN_2] = DI2_IO_PIN,
};

int digital_in_raw_level(digital_in_ch_t ch) {
    if (ch >= DIGITAL_IN_COUNT) {
        return -1;
    }
    return gpio_get_level(s_di_pin[ch]);
}

bool digital_in_is_on(digital_in_ch_t ch) {
    return digital_in_raw_level(ch) == DI_ON_LEVEL;
}
