/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  lệnh console hệ thống (info, pins, tasks, reboot) và đăng ký các nhóm lệnh
 ******************************************************************************
**/

#include "shell.h"

#include <stdio.h>

#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_timer.h"

#include "app_cfg.h"
#include "io_cfg.h"
#include "sys_cfg.h"
#include "task_list.h"

static int cmd_info(int argc, char** argv) {
    const esp_app_desc_t* app = esp_app_get_description();
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flash_size = 0;
    esp_flash_get_size(NULL, &flash_size);
    uint32_t heap_free = 0, heap_min = 0;
    sys_heap_info(&heap_free, &heap_min);

    printf("firmware : %s %s\n", app->project_name, app->version);
    printf("build    : %s %s, IDF %s\n", app->date, app->time, app->idf_ver);
    printf("chip     : ESP32-S3 rev v%d.%d, %d core\n", chip.revision / 100, chip.revision % 100, chip.cores);
    printf("flash    : %lu MB\n", (unsigned long)(flash_size >> 20));
    printf("reset    : %s\n", sys_reset_reason_str());
    printf("uptime   : %lld s\n", esp_timer_get_time() / 1000000);
    printf("heap     : %lu B trống (nhỏ nhất %lu B)\n", (unsigned long)heap_free, (unsigned long)heap_min);
    return 0;
}

static int cmd_pins(int argc, char** argv) {
    printf("bảng chân (schematic v2, 04/12/2026):\n");
    io_pin_table_print();
    return 0;
}

static int cmd_tasks(int argc, char** argv) {
    task_info_dump();
    return 0;
}

static int cmd_reboot(int argc, char** argv) {
    sys_ctrl_reset(100);
    return 0;
}

static const esp_console_cmd_t s_cmds[] = {
    { .command = "info",    .help = "Phiên bản firmware, chip, lý do reset, heap", .func = cmd_info },
    { .command = "pins",    .help = "Bảng gán chân đang biên dịch vào firmware", .func = cmd_pins },
    { .command = "tasks",   .help = "Bảng task và stack còn trống", .func = cmd_tasks },
    { .command = "reboot",  .help = "Khởi động lại", .func = cmd_reboot },
};

int shell_save_cfg(const char* ns, const char* key, const char* value, const char* label) {
    esp_err_t err = app_cfg_set_str(ns, key, value);
    if (err != ESP_OK) {
        printf("ghi NVS lỗi: %s\n", esp_err_to_name(err));
        return 1;
    }
    printf("đã lưu %s. Gõ `reboot` để áp dụng.\n", label);
    return 0;
}

esp_err_t shell_register_table(const esp_console_cmd_t* cmds, size_t count) {
    for (size_t i = 0; i < count; i++) {
        esp_err_t err = esp_console_cmd_register(&cmds[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

esp_err_t shell_register_commands(void) {
    esp_err_t err = shell_register_table(s_cmds, sizeof(s_cmds) / sizeof(s_cmds[0]));
    if (err == ESP_OK) {
        err = shell_io_register();
    }
    if (err == ESP_OK) {
        err = shell_fio_register();
    }
    if (err == ESP_OK) {
        err = shell_net_register();
    }
    if (err == ESP_OK) {
        err = shell_node_register();
    }
    return err;
}
