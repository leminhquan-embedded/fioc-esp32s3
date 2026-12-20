/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  một LED RGB địa chỉ hóa (kiểu WS2812) trên DevKit, phát bằng RMT
 ******************************************************************************
**/

#ifndef __LED_RGB_H__
#define __LED_RGB_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"

/* mỗi lúc chỉ mở một chân; mở chân khác thì led_rgb_deinit() trước */
extern esp_err_t led_rgb_init(gpio_num_t pin);
extern esp_err_t led_rgb_deinit(void);

extern esp_err_t led_rgb_set(uint8_t r, uint8_t g, uint8_t b);

#ifdef __cplusplus
}
#endif

#endif /* __LED_RGB_H__ */
