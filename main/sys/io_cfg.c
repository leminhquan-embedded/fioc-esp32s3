/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  khởi tạo IO về trạng thái an toàn, bus I2C và SPI
 ******************************************************************************
**/

#include "io_cfg.h"

#include <stdio.h>

#include "esp_check.h"
#include "esp_log.h"

static const char* TAG = "io_cfg";

static i2c_master_bus_handle_t s_i2c_bus = NULL;
static bool s_spi_ready = false;

/*****************************************************************************
 * bảng chân
 *****************************************************************************/
typedef struct {
    const char* name;
    int gpio;
} io_pin_row_t;

#define IO_PIN_ROW_(name, pin) { #name, pin },
static const io_pin_row_t s_pin_table[] = { IO_PIN_LIST(IO_PIN_ROW_) };
#undef IO_PIN_ROW_

#define IO_PIN_TABLE_SIZE   (sizeof(s_pin_table) / sizeof(s_pin_table[0]))

static esp_err_t io_pin_table_check(void) {
    esp_err_t err = ESP_OK;

    for (size_t i = 0; i < IO_PIN_TABLE_SIZE; i++) {
        for (size_t j = i + 1; j < IO_PIN_TABLE_SIZE; j++) {
            if (s_pin_table[i].gpio != GPIO_NUM_NC && s_pin_table[i].gpio == s_pin_table[j].gpio) {
                ESP_LOGE(TAG, "trùng chân GPIO%d: %s và %s", s_pin_table[i].gpio, s_pin_table[i].name, s_pin_table[j].name);
                err = ESP_ERR_INVALID_STATE;
            }
        }
    }

    return err;
}

void io_pin_table_print(void) {
    for (size_t i = 0; i < IO_PIN_TABLE_SIZE; i++) {
        if (s_pin_table[i].gpio == GPIO_NUM_NC) {
            printf("  %-10s NC\n", s_pin_table[i].name);
        }
        else {
            printf("  %-10s GPIO%d\n", s_pin_table[i].name, s_pin_table[i].gpio);
        }
    }
}

/*****************************************************************************
 * gpio
 *****************************************************************************/
/* Đặt mức trước rồi mới bật ngõ ra, để chân không chớp mức sai khi vừa cấu hình.
 * INPUT_OUTPUT để đọc lại được mức thật tại chân. */
static esp_err_t io_output_init(gpio_num_t pin, int level) {
    ESP_RETURN_ON_ERROR(gpio_set_level(pin, level), TAG, "set level GPIO%d", pin);

    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_INPUT_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&cfg);
}

static esp_err_t io_input_init(gpio_num_t pin, bool pull_up) {
    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = pull_up ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&cfg);
}

static esp_err_t io_gpio_init(void) {
    /* DO tắt trước mọi việc khác */
    ESP_RETURN_ON_ERROR(io_output_init(DO1_CTRL_IO_PIN, !DO_CTRL_ON_LEVEL), TAG, "do1");
    ESP_RETURN_ON_ERROR(io_output_init(DO2_CTRL_IO_PIN, !DO_CTRL_ON_LEVEL), TAG, "do2");

    /* W5500: bỏ chọn và giữ reset cho tới khi driver ethernet tiếp quản (M3) */
    ESP_RETURN_ON_ERROR(io_output_init(ETH_CS_IO_PIN, 1), TAG, "eth cs");
    ESP_RETURN_ON_ERROR(io_output_init(ETH_RST_IO_PIN, 0), TAG, "eth rst");
    ESP_RETURN_ON_ERROR(io_input_init(ETH_INT_IO_PIN, true), TAG, "eth int");

    /* Board v2 có điện trở kéo lên ngoài (DI 10k, ST 12.4k, RDY 10k). Vẫn bật kéo lên
     * trong chip (~45k, song song với điện trở ngoài nên không đáng kể) để DevKit trần
     * không có thiết bị đọc ổn định: DI = off, ST = OK, thay vì chân thả nổi (08/12/2026). */
    ESP_RETURN_ON_ERROR(io_input_init(DI1_IO_PIN, true), TAG, "di1");
    ESP_RETURN_ON_ERROR(io_input_init(DI2_IO_PIN, true), TAG, "di2");
    ESP_RETURN_ON_ERROR(io_input_init(DO1_ST_IO_PIN, true), TAG, "do1 st");
    ESP_RETURN_ON_ERROR(io_input_init(DO2_ST_IO_PIN, true), TAG, "do2 st");
    /* RDY: board có R28 10k kéo lên (đã thấy trong Gerber, docs/PINMAP_V2.md mục 7 dòng 4); bật thêm kéo lên
     * trong chip để chân không thả nổi nếu R28 chưa hàn. task_fio đọc mức chân, không dùng ngắt. */
    ESP_RETURN_ON_ERROR(io_input_init(ADS_RDY_IO_PIN, true), TAG, "ads rdy");

    return ESP_OK;
}

/*****************************************************************************
 * bus
 *****************************************************************************/
static esp_err_t io_i2c_init(void) {
    const i2c_master_bus_config_t cfg = {
        .i2c_port = IO_I2C_PORT,
        .sda_io_num = I2C_SDA_IO_PIN,
        .scl_io_num = I2C_SCL_IO_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        /* board có 4.7 kΩ; pull-up trong chip để DevKit trần vẫn quét được */
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&cfg, &s_i2c_bus);
}

static esp_err_t io_spi_init(void) {
    const spi_bus_config_t cfg = {
        .mosi_io_num = ETH_MOSI_IO_PIN,
        .miso_io_num = ETH_MISO_IO_PIN,
        .sclk_io_num = ETH_SCK_IO_PIN,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(IO_ETH_SPI_HOST, &cfg, SPI_DMA_CH_AUTO), TAG, "spi bus");
    s_spi_ready = true;
    return ESP_OK;
}

/*****************************************************************************
 * public
 *****************************************************************************/
esp_err_t io_init(void) {
    ESP_RETURN_ON_ERROR(io_pin_table_check(), TAG, "io_cfg.h có chân trùng");
    ESP_RETURN_ON_ERROR(io_gpio_init(), TAG, "gpio");
    /* driver W5500 của esp_eth gắn ngắt chân INT qua dịch vụ ISR dùng chung */
    ESP_RETURN_ON_ERROR(gpio_install_isr_service(0), TAG, "gpio isr service");
    ESP_RETURN_ON_ERROR(io_i2c_init(), TAG, "i2c");
    ESP_RETURN_ON_ERROR(io_spi_init(), TAG, "spi");
    ESP_LOGI(TAG, "io init OK");
    return ESP_OK;
}

i2c_master_bus_handle_t io_i2c_bus(void) {
    return s_i2c_bus;
}

bool io_spi_bus_ready(void) {
    return s_spi_ready;
}
