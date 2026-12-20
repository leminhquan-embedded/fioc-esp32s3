/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  RS485 qua module TTL-RS485 tự đổi chiều (UART thường, không có DE)
 ******************************************************************************
**/

#include "rs485.h"

#include "freertos/FreeRTOS.h"
#include "driver/uart.h"
#include "esp_check.h"

#include "io_cfg.h"

static const char* TAG = "rs485";

#define RS485_RX_BUF_SIZE           (256)   /* driver UART cấp phát bộ đệm này từ heap */

esp_err_t rs485_init(uint32_t baud) {
    const uart_config_t cfg = {
        .baud_rate = (int)baud,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_RETURN_ON_ERROR(uart_driver_install(IO_RS485_UART, RS485_RX_BUF_SIZE, 0, 0, NULL, 0), TAG, "install");
    ESP_RETURN_ON_ERROR(uart_param_config(IO_RS485_UART, &cfg), TAG, "param");
    ESP_RETURN_ON_ERROR(uart_set_pin(IO_RS485_UART, RS485_TX_IO_PIN, RS485_RX_IO_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE), TAG, "pin");

    /* module tự đổi chiều theo đường TX: dùng chế độ UART thường, không dùng RS485 half-duplex của driver */
    return uart_set_mode(IO_RS485_UART, UART_MODE_UART);
}

int rs485_write(const uint8_t* data, size_t len) {
    return uart_write_bytes(IO_RS485_UART, data, len);
}

int rs485_read(uint8_t* buf, size_t len, uint32_t timeout_ms) {
    return uart_read_bytes(IO_RS485_UART, buf, len, pdMS_TO_TICKS(timeout_ms));
}

void rs485_flush_rx(void) {
    uart_flush_input(IO_RS485_UART);
}
