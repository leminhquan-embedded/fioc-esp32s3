/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  task console: REPL trên UART0 (cổng CH343 của DevKit)
 ******************************************************************************
**/

#include "task_console.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#include "esp_console.h"
#include "esp_log.h"
#include "linenoise/linenoise.h"
#include "sdkconfig.h"

#include "shell.h"

static const char* TAG = "task_console";

#define CONSOLE_UART                    (CONFIG_ESP_CONSOLE_UART_NUM)
#define CONSOLE_MAX_LINE                (256)
#define CONSOLE_PROMPT                  "fioc> "

/* Giống esp_console_new_repl_uart() của IDF, nhưng vòng đọc chạy trong task
 * của bảng task_list thay vì task do IDF tự tạo. */
static esp_err_t console_init(void) {
    fflush(stdout);
    fsync(fileno(stdout));

    /* idf_monitor / PuTTY gửi CR khi nhấn Enter */
    uart_vfs_dev_port_set_rx_line_endings(CONSOLE_UART, ESP_LINE_ENDINGS_CR);
    uart_vfs_dev_port_set_tx_line_endings(CONSOLE_UART, ESP_LINE_ENDINGS_CRLF);

    const uart_config_t uart_cfg = {
        .baud_rate = CONFIG_ESP_CONSOLE_UART_BAUDRATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .source_clk = UART_SCLK_XTAL,
    };
    ESP_ERROR_CHECK(uart_driver_install(CONSOLE_UART, 256, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(CONSOLE_UART, &uart_cfg));
    uart_vfs_dev_use_driver(CONSOLE_UART);
    setvbuf(stdin, NULL, _IONBF, 0);

    esp_console_config_t console_cfg = ESP_CONSOLE_CONFIG_DEFAULT();
    console_cfg.max_cmdline_length = CONSOLE_MAX_LINE;
    ESP_ERROR_CHECK(esp_console_init(&console_cfg));

    linenoiseSetMultiLine(1);
    linenoiseSetCompletionCallback(&esp_console_get_completion);
    linenoiseSetHintsCallback((linenoiseHintsCallback*)&esp_console_get_hint);
    linenoiseHistorySetMaxLen(20);
    linenoiseSetMaxLineLen(CONSOLE_MAX_LINE);
    linenoiseAllowEmpty(false);

    /* terminal không hiểu escape sequence (vd Serial Monitor) thì chạy chế độ đơn giản */
    if (linenoiseProbe() != 0) {
        linenoiseSetDumbMode(1);
    }

    ESP_ERROR_CHECK(esp_console_register_help_command());
    return shell_register_commands();
}

void task_console_handler(void* argv) {
    (void)argv;

    if (console_init() != ESP_OK) {
        ESP_LOGE(TAG, "console init lỗi");
        vTaskDelete(NULL);
    }

    printf("\nGõ 'help' để xem lệnh.\n");

    while (1) {
        char* line = linenoise(CONSOLE_PROMPT);
        if (line == NULL) {
            continue;
        }

        linenoiseHistoryAdd(line);

        int ret = 0;
        esp_err_t err = esp_console_run(line, &ret);
        if (err == ESP_ERR_NOT_FOUND) {
            printf("không có lệnh '%s'\n", line);
        }
        else if (err == ESP_OK && ret != 0) {
            printf("lệnh trả mã %d\n", ret);
        }
        else if (err != ESP_OK && err != ESP_ERR_INVALID_ARG) {
            printf("lỗi: %s\n", esp_err_to_name(err));
        }

        linenoiseFree(line);
    }
}
