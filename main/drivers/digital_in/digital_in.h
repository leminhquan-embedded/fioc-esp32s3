/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  đọc digital input qua opto PC817 (mức 0 tại chân = ON)
 ******************************************************************************
**/

#ifndef __DIGITAL_IN_H__
#define __DIGITAL_IN_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

typedef enum {
    DIGITAL_IN_1 = 0,
    DIGITAL_IN_2,
    DIGITAL_IN_COUNT,
} digital_in_ch_t;

/* true = có tín hiệu vào (tiếp điểm đóng về GND) */
extern bool digital_in_is_on(digital_in_ch_t ch);

/* mức thô tại GPIO, -1 nếu sai kênh */
extern int digital_in_raw_level(digital_in_ch_t ch);

#ifdef __cplusplus
}
#endif

#endif /* __DIGITAL_IN_H__ */
