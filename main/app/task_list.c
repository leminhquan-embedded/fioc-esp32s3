/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  bảng mọi task của firmware (nhìn file này là biết hệ thống có gì)
 ******************************************************************************
**/

#include "task_list.h"

#include <stdio.h>

#include "esp_log.h"

#include "task_fio.h"
#include "task_life.h"
#include "task_console.h"
#include "task_cloud.h"
#include "task_node.h"

static const char* TAG = "task_list";

/*****************************************************************************
 * stack và TCB tĩnh
 *****************************************************************************/
#define TASK_FIO_STACK_SIZE             (4096)
#define TASK_LIFE_STACK_SIZE            (3072)
#define TASK_CONSOLE_STACK_SIZE         (6144)
#define TASK_CLOUD_STACK_SIZE           (6144)
#define TASK_NODE_STACK_SIZE            (4096)

static StackType_t s_fio_stack[TASK_FIO_STACK_SIZE];
static StaticTask_t s_fio_tcb;
static StackType_t s_life_stack[TASK_LIFE_STACK_SIZE];
static StaticTask_t s_life_tcb;
static StackType_t s_console_stack[TASK_CONSOLE_STACK_SIZE];
static StaticTask_t s_console_tcb;
static StackType_t s_cloud_stack[TASK_CLOUD_STACK_SIZE];
static StaticTask_t s_cloud_tcb;
static StackType_t s_node_stack[TASK_NODE_STACK_SIZE];
static StaticTask_t s_node_tcb;

/*****************************************************************************
 * bảng task
 *****************************************************************************/
app_task_t app_task_table[] = {
    /* Ưu tiên (D-FW12): Field I/O > node/Modbus > mạng > console. Wi-Fi/lwIP của IDF chạy ở ưu tiên 18-23. */
    /* id                handler                  prio  stack                     info            stack buf         tcb */
    {TASK_FIO_ID,        task_fio_handler,        6,    TASK_FIO_STACK_SIZE,      "task_fio",     s_fio_stack,      &s_fio_tcb,     NULL},
    {TASK_LIFE_ID,       task_life_handler,       5,    TASK_LIFE_STACK_SIZE,     "task_life",    s_life_stack,     &s_life_tcb,    NULL},
    {TASK_CONSOLE_ID,    task_console_handler,    2,    TASK_CONSOLE_STACK_SIZE,  "task_console", s_console_stack,  &s_console_tcb, NULL},
    {TASK_CLOUD_ID,      task_cloud_handler,      3,    TASK_CLOUD_STACK_SIZE,    "task_cloud",   s_cloud_stack,    &s_cloud_tcb,   NULL},
    {TASK_NODE_ID,       task_node_handler,       4,    TASK_NODE_STACK_SIZE,     "task_node",    s_node_stack,     &s_node_tcb,    NULL},

    /* END OF TABLE */
    {EOT_TASK_ID,        NULL,                    0,    0,                        NULL,           NULL,             NULL,           NULL},
};

/*****************************************************************************
 * tạo task
 *****************************************************************************/
esp_err_t task_create_table(app_task_t* table) {
    /* kiểm trước, chưa tạo task nào nếu bảng sai */
    for (uint8_t i = 0; table[i].task_handler != NULL; i++) {
        if (table[i].task_id != i) {
            ESP_LOGE(TAG, "dòng %u có task_id %u: enum và bảng lệch thứ tự", i, table[i].task_id);
            return ESP_ERR_INVALID_STATE;
        }
    }

    for (uint8_t i = 0; table[i].task_handler != NULL; i++) {
        table[i].task_handle = xTaskCreateStatic(table[i].task_handler,
                                                 table[i].task_info,
                                                 table[i].stack_size,
                                                 NULL,
                                                 table[i].task_priority,
                                                 table[i].stack_buf,
                                                 table[i].tcb_buf);
        if (table[i].task_handle == NULL) {
            ESP_LOGE(TAG, "tạo %s lỗi", table[i].task_info);
            return ESP_FAIL;
        }
    }

    return ESP_OK;
}

void task_info_dump(void) {
    printf("  %-14s %-3s %-5s %-6s %s\n", "task", "id", "prio", "stack", "stack trống nhỏ nhất");
    for (uint8_t i = 0; app_task_table[i].task_handler != NULL; i++) {
        const app_task_t* t = &app_task_table[i];
        unsigned free_min = t->task_handle ? (unsigned)uxTaskGetStackHighWaterMark(t->task_handle) : 0;
        printf("  %-14s %-3u %-5u %-6lu %u B\n", t->task_info, t->task_id, (unsigned)t->task_priority,
               (unsigned long)t->stack_size, free_min);
    }
}
