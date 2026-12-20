/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  ADS1115 (TI) qua I2C: chuyển đổi single-shot, chân ALERT/RDY báo xong
 ******************************************************************************
**/

#include "ads1115.h"

#include "esp_check.h"

#include "io_cfg.h"

static const char* TAG = "ads1115";

#define ADS_REG_CONVERSION              (0x00)
#define ADS_REG_CONFIG                  (0x01)
#define ADS_REG_LO_THRESH               (0x02)
#define ADS_REG_HI_THRESH               (0x03)

#define ADS_CFG_OS                      (1u << 15)
#define ADS_CFG_MODE_SINGLE             (1u << 8)
#define ADS_CFG_COMP_QUE_1              (0u)        /* 00b: bật chân ALERT/RDY, báo sau 1 lần */

#define ADS_I2C_HZ                      (400000)
#define ADS_I2C_TIMEOUT_MS              (10)

static i2c_master_dev_handle_t s_dev = NULL;

static esp_err_t write_reg(uint8_t reg, uint16_t val) {
    const uint8_t buf[3] = { reg, (uint8_t)(val >> 8), (uint8_t)(val & 0xFF) };
    return i2c_master_transmit(s_dev, buf, sizeof(buf), ADS_I2C_TIMEOUT_MS);
}

static esp_err_t read_reg(uint8_t reg, uint16_t* val) {
    uint8_t rx[2];
    ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(s_dev, &reg, 1, rx, sizeof(rx), ADS_I2C_TIMEOUT_MS), TAG, "đọc reg %u", reg);
    *val = (uint16_t)((rx[0] << 8) | rx[1]);
    return ESP_OK;
}

esp_err_t ads1115_init(i2c_master_bus_handle_t bus, uint8_t addr) {
    if (bus == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    if (s_dev == NULL) {
        const i2c_device_config_t cfg = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = addr,
            .scl_speed_hz = ADS_I2C_HZ,
        };
        ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &cfg, &s_dev), TAG, "add device");
    }

    /* Lo_thresh MSB = 0, Hi_thresh MSB = 1: ALERT/RDY thành chân conversion-ready */
    ESP_RETURN_ON_ERROR(write_reg(ADS_REG_LO_THRESH, 0x0000), TAG, "lo_thresh");
    ESP_RETURN_ON_ERROR(write_reg(ADS_REG_HI_THRESH, 0x8000), TAG, "hi_thresh");
    return ESP_OK;
}

bool ads1115_ready(void) {
    return s_dev != NULL;
}

esp_err_t ads1115_start(ads1115_mux_t mux, ads1115_pga_t pga, ads1115_dr_t dr) {
    if (s_dev == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    uint16_t cfg = ADS_CFG_OS | ((uint16_t)mux << 12) | ((uint16_t)pga << 9) | ADS_CFG_MODE_SINGLE
                 | ((uint16_t)dr << 5) | ADS_CFG_COMP_QUE_1;     /* COMP_MODE, COMP_POL, COMP_LAT = 0 */
    return write_reg(ADS_REG_CONFIG, cfg);
}

bool ads1115_rdy_pin(void) {
    return gpio_get_level(ADS_RDY_IO_PIN) == 0;
}

esp_err_t ads1115_busy(bool* busy) {
    if (s_dev == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    uint16_t cfg = 0;
    ESP_RETURN_ON_ERROR(read_reg(ADS_REG_CONFIG, &cfg), TAG, "config");
    *busy = (cfg & ADS_CFG_OS) == 0;            /* OS đọc 0 = đang chuyển đổi */
    return ESP_OK;
}

esp_err_t ads1115_read(int16_t* raw) {
    if (s_dev == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    uint16_t v = 0;
    ESP_RETURN_ON_ERROR(read_reg(ADS_REG_CONVERSION, &v), TAG, "conversion");
    *raw = (int16_t)v;
    return ESP_OK;
}

float ads1115_fsr_mv(ads1115_pga_t pga) {
    switch (pga) {
    case ADS1115_PGA_6144MV: return 6144.0f;
    case ADS1115_PGA_4096MV: return 4096.0f;
    default:                 return 2048.0f;
    }
}
