/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  tiện ích hệ thống: NVS, lý do reset, heap, reset
 ******************************************************************************
**/

#ifndef __SYS_CFG_H__
#define __SYS_CFG_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "esp_err.h"

/* khởi tạo NVS; hỏng hoặc khác phiên bản thì xóa rồi khởi tạo lại */
extern esp_err_t sys_nvs_init(void);

extern const char* sys_reset_reason_str(void);

/* ms kể từ lúc boot (esp_timer). Chưa phải giờ thật: chưa có SNTP (D-FW08). */
extern int64_t sys_uptime_ms(void);
extern void sys_heap_info(uint32_t* free_size, uint32_t* min_free_size);

/* in log, chờ delay_ms cho log ra hết rồi reset */
extern void sys_ctrl_reset(uint32_t delay_ms);

#ifdef __cplusplus
}
#endif

#endif /* __SYS_CFG_H__ */
