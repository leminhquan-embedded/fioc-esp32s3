/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  ADS1115 (TI) qua I2C: chuyển đổi single-shot, chân ALERT/RDY báo xong
 ******************************************************************************
**/

#ifndef __ADS1115_H__
#define __ADS1115_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

/*
 * Mã thanh ghi theo datasheet TI SBAS444E (12/2024), mục 8.1:
 *   con trỏ 00 = Conversion, 01 = Config, 10 = Lo_thresh, 11 = Hi_thresh.
 * Config: OS[15] (ghi 1 = bắt đầu; đọc 1 = không bận), MUX[14:12], PGA[11:9], MODE[8] (1 = single-shot),
 *   DR[7:5], COMP_MODE[4], COMP_POL[3] (0 = mức thấp), COMP_LAT[2], COMP_QUE[1:0].
 * Chân ALERT/RDY làm conversion-ready khi Hi_thresh MSB = 1, Lo_thresh MSB = 0 và COMP_QUE != 11;
 *   ở single-shot chân xuống thấp khi chuyển đổi xong (COMP_POL = 0). Chân cần điện trở kéo lên (R28 10k).
 */

typedef enum {
    ADS1115_MUX_AIN0_AIN1 = 0,      /* 000b: AI kênh 1 (vi sai) */
    ADS1115_MUX_AIN2_AIN3 = 3,      /* 011b: AI kênh 2 (vi sai) */
} ads1115_mux_t;

typedef enum {
    ADS1115_PGA_6144MV = 0,
    ADS1115_PGA_4096MV = 1,         /* 001b: ±4.096 V, 1 LSB = 125 µV */
    ADS1115_PGA_2048MV = 2,
} ads1115_pga_t;

typedef enum {
    ADS1115_DR_8SPS = 0,
    ADS1115_DR_128SPS = 4,          /* 100b: mặc định, chuyển đổi ~7.8 ms */
    ADS1115_DR_860SPS = 7,
} ads1115_dr_t;

/* thêm thiết bị vào bus (400 kHz), đặt ngưỡng để ALERT/RDY làm chân conversion-ready.
 * Trả lỗi nếu ADS1115 không trả lời; gọi lại được. */
extern esp_err_t ads1115_init(i2c_master_bus_handle_t bus, uint8_t addr);

extern bool ads1115_ready(void);

/* bắt đầu một lần chuyển đổi single-shot */
extern esp_err_t ads1115_start(ads1115_mux_t mux, ads1115_pga_t pga, ads1115_dr_t dr);

/* chân RDY đang báo "xong" (mức thấp)? Không qua I2C. */
extern bool ads1115_rdy_pin(void);

/* đọc bit OS của Config: *busy = true khi đang chuyển đổi */
extern esp_err_t ads1115_busy(bool* busy);

/* đọc kết quả (số có dấu 16 bit) */
extern esp_err_t ads1115_read(int16_t* raw);

/* nửa dải đo theo PGA, mV (vd 4096 cho ADS1115_PGA_4096MV) */
extern float ads1115_fsr_mv(ads1115_pga_t pga);

#ifdef __cplusplus
}
#endif

#endif /* __ADS1115_H__ */
