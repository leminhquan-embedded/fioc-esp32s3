/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  lệnh console đọc thẳng phần cứng (bring-up): di, st, i2cscan, led, rs485
 ******************************************************************************
**/

#include "shell.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "io_cfg.h"
#include "digital_in.h"
#include "bts5210.h"
#include "led_rgb.h"
#include "rs485.h"

/*
 * Các lệnh này CHỈ ĐỌC phần cứng (mức chân thô) để bring-up. Điều khiển DO dùng lệnh `do` (shell_fio.c),
 * đi qua app_fio để có khóa lỗi và nguồn lệnh.
 */

static int cmd_di(int argc, char** argv) {
    for (int i = 0; i < DIGITAL_IN_COUNT; i++) {
        printf("DI%d: %-3s (GPIO mức %d, chưa chống dội; giá trị đã chống dội xem `fio`)\n", i + 1,
               digital_in_is_on((digital_in_ch_t)i) ? "ON" : "off",
               digital_in_raw_level((digital_in_ch_t)i));
    }
    return 0;
}

/* st: mức thô chân IN / ST của BTS5210G */
static int cmd_st(int argc, char** argv) {
    for (int i = 0; i < BTS5210_CH_COUNT; i++) {
        bts5210_ch_t ch = (bts5210_ch_t)i;
        printf("DO%d: IN mức %d, ST mức %d -> %s\n", i + 1, bts5210_get_cmd(ch) ? 1 : 0,
               bts5210_st_level(ch), bts5210_diag_str(bts5210_diag(ch)));
    }
    printf("(OPEN_LOAD khi tắt chỉ đúng nếu OUT có điện trở kéo lên Vbb, board v2 chưa có)\n");
    return 0;
}

static int cmd_i2cscan(int argc, char** argv) {
    i2c_master_bus_handle_t bus = io_i2c_bus();
    if (bus == NULL) {
        printf("bus I2C chưa khởi tạo\n");
        return 1;
    }

    int found = 0;
    for (uint16_t addr = 0x08; addr < 0x78; addr++) {
        if (i2c_master_probe(bus, addr, 20) == ESP_OK) {
            printf("  0x%02X%s\n", addr, (addr == I2C_ADDR_ADS1115) ? " (ADS1115)" : "");
            found++;
        }
    }
    printf("%d thiết bị\n", found);
    return 0;
}

/* led: dò chân LED RGB của DevKit */
static int cmd_led(int argc, char** argv) {
    if (argc != 2 || (atoi(argv[1]) != 38 && atoi(argv[1]) != 48)) {
        printf("cú pháp: led <38|48>   (nháy đỏ, xanh lá, xanh dương rồi tắt)\n");
        return 1;
    }

    gpio_num_t pin = (gpio_num_t)atoi(argv[1]);
    esp_err_t err = led_rgb_init(pin);
    if (err != ESP_OK) {
        printf("mở RMT trên GPIO%d lỗi: %s\n", pin, esp_err_to_name(err));
        return 1;
    }

    static const uint8_t colors[][3] = { {32, 0, 0}, {0, 32, 0}, {0, 0, 32}, {0, 0, 0} };
    static const char* names[] = { "đỏ", "xanh lá", "xanh dương", "tắt" };
    for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++) {
        printf("GPIO%d: %s\n", pin, names[i]);
        led_rgb_set(colors[i][0], colors[i][1], colors[i][2]);
        vTaskDelay(pdMS_TO_TICKS(600));
    }

    led_rgb_deinit();
    gpio_reset_pin(pin);
    printf("LED đổi màu đúng thứ tự thì đặt LED_RGB_IO_PIN = GPIO_NUM_%d trong sys/io_cfg.h\n", pin);
    return 0;
}

/* rs485: phát / nhận byte thô (để thử đường dây; đọc cảm biến dùng lệnh `mb`) */
static int cmd_rs485(int argc, char** argv) {
    if (argc == 3 && !strcmp(argv[1], "tx")) {
        int n = rs485_write((const uint8_t*)argv[2], strlen(argv[2]));
        printf("đã phát %d byte\n", n);
        return (n < 0) ? 1 : 0;
    }

    if ((argc == 2 || argc == 3) && !strcmp(argv[1], "rx")) {
        uint32_t timeout_ms = (argc == 3) ? (uint32_t)atoi(argv[2]) : 1000;
        uint8_t buf[64];
        int n = rs485_read(buf, sizeof(buf), timeout_ms);
        printf("nhận %d byte:", n);
        for (int i = 0; i < n; i++) {
            printf(" %02X", buf[i]);
        }
        printf("\n");
        return (n < 0) ? 1 : 0;
    }

    printf("cú pháp: rs485 tx <chuỗi> | rs485 rx [ms]   (9600 8N1)\n");
    return 1;
}

static const esp_console_cmd_t s_cmds[] = {
    { .command = "di",      .help = "Mức thô DI1, DI2", .func = cmd_di },
    { .command = "st",      .help = "Mức thô chân IN / ST của BTS5210G", .func = cmd_st },
    { .command = "i2cscan", .help = "Quét bus I2C (ADS1115 ở 0x48)", .func = cmd_i2cscan },
    { .command = "led",     .help = "Dò chân LED RGB của DevKit", .hint = "<38|48>", .func = cmd_led },
    { .command = "rs485",   .help = "Phát / nhận thô trên RS485", .hint = "tx <chuỗi> | rx [ms]", .func = cmd_rs485 },
};

esp_err_t shell_io_register(void) {
    return shell_register_table(s_cmds, sizeof(s_cmds) / sizeof(s_cmds[0]));
}
