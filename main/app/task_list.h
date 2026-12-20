/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  bảng mọi task của firmware (nhìn file này là biết hệ thống có gì)
 ******************************************************************************
**/

#ifndef __TASK_LIST_H__
#define __TASK_LIST_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"

/*
 * FreeRTOS thuần, task cấp phát tĩnh. Không dùng rk của EPCB (người dùng chốt 13/12/2026);
 * chỉ mượn cách tổ chức: một bảng task duy nhất.
 *
 * Quy tắc: thứ tự enum phải trùng thứ tự dòng trong app_task_table[]
 * (task_create_table() kiểm và từ chối nếu lệch).
 */
enum {
    TASK_FIO_ID = 0,
    TASK_LIFE_ID,
    TASK_CONSOLE_ID,
    TASK_CLOUD_ID,
    TASK_NODE_ID,

    /* END OF TASK TABLE */
    EOT_TASK_ID,
};

typedef struct {
    uint8_t task_id;
    TaskFunction_t task_handler;
    UBaseType_t task_priority;
    uint32_t stack_size;                /* byte */
    const char* task_info;

    /* cấp phát tĩnh */
    StackType_t* stack_buf;
    StaticTask_t* tcb_buf;
    TaskHandle_t task_handle;
} app_task_t;

extern app_task_t app_task_table[];

extern esp_err_t task_create_table(app_task_t* table);
extern void task_info_dump(void);

#ifdef __cplusplus
}
#endif

#endif /* __TASK_LIST_H__ */
