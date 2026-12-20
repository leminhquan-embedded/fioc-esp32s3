/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  một LED RGB địa chỉ hóa (kiểu WS2812) trên DevKit, phát bằng RMT
 ******************************************************************************
**/

#include "led_rgb.h"

#include "driver/rmt_tx.h"
#include "esp_check.h"

static const char* TAG = "led_rgb";

/* Clock RMT 10 MHz: 1 tick = 0.1 us.
 * Bit 0: cao 0.3 us, thấp 0.9 us. Bit 1: cao 0.9 us, thấp 0.3 us.
 * Thứ tự byte G, R, B; MSB trước. [ASSUMPTION: timing WS2812 phổ biến,
 * LED trên DevKit clone chưa biết mã, kiểm bằng mắt khi chạy `led`] */
#define LED_RGB_RMT_RES_HZ          (10 * 1000 * 1000)
#define LED_RGB_T0H                 (3)
#define LED_RGB_T0L                 (9)
#define LED_RGB_T1H                 (9)
#define LED_RGB_T1L                 (3)

static rmt_channel_handle_t s_chan = NULL;
static rmt_encoder_handle_t s_enc = NULL;

esp_err_t led_rgb_init(gpio_num_t pin) {
    if (s_chan != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    const rmt_tx_channel_config_t chan_cfg = {
        .gpio_num = pin,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = LED_RGB_RMT_RES_HZ,
        .mem_block_symbols = 48,
        .trans_queue_depth = 1,
    };
    ESP_RETURN_ON_ERROR(rmt_new_tx_channel(&chan_cfg, &s_chan), TAG, "rmt channel");

    const rmt_bytes_encoder_config_t enc_cfg = {
        .bit0 = { .level0 = 1, .duration0 = LED_RGB_T0H, .level1 = 0, .duration1 = LED_RGB_T0L },
        .bit1 = { .level0 = 1, .duration0 = LED_RGB_T1H, .level1 = 0, .duration1 = LED_RGB_T1L },
        .flags.msb_first = 1,
    };
    esp_err_t err = rmt_new_bytes_encoder(&enc_cfg, &s_enc);
    if (err == ESP_OK) {
        err = rmt_enable(s_chan);
    }
    if (err != ESP_OK) {
        led_rgb_deinit();
    }
    return err;
}

esp_err_t led_rgb_deinit(void) {
    if (s_chan != NULL) {
        rmt_disable(s_chan);
        rmt_del_channel(s_chan);
        s_chan = NULL;
    }
    if (s_enc != NULL) {
        rmt_del_encoder(s_enc);
        s_enc = NULL;
    }
    return ESP_OK;
}

esp_err_t led_rgb_set(uint8_t r, uint8_t g, uint8_t b) {
    if (s_chan == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    /* bộ đệm phải còn sống tới khi phát xong: chờ ngay dưới đây */
    const uint8_t grb[3] = { g, r, b };
    const rmt_transmit_config_t tx_cfg = { .loop_count = 0 };

    ESP_RETURN_ON_ERROR(rmt_transmit(s_chan, s_enc, grb, sizeof(grb), &tx_cfg), TAG, "transmit");
    return rmt_tx_wait_all_done(s_chan, 100);
}
