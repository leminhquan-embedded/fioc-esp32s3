/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  Modbus RTU master tối thiểu: một lần hỏi - đáp qua RS485 (đọc function 03 / 04)
 ******************************************************************************
**/

#ifndef __APP_MODBUS_H__
#define __APP_MODBUS_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "modbus_rtu.h"

#define APP_MODBUS_RAW_MAX               (64)

/* Tạo khóa dùng chung bus RS485 (task_node và lệnh console `mb` không được hỏi cùng lúc). Gọi trong app_main. */
extern esp_err_t app_modbus_init(void);

/*
 * Hỏi slave `id`: đọc `qty` thanh ghi từ `addr` bằng function `fn` (3 hoặc 4).
 * regs: kết quả (khi trả MODBUS_OK). exception: mã exception khi MODBUS_ERR_EXCEPTION (có thể NULL).
 * raw / raw_len: các byte nhận được, để in ra khi dò lỗi (có thể NULL).
 * Chặn tối đa khoảng APP_MODBUS_TIMEOUT_MS; không gọi từ callback / ISR.
 */
extern modbus_err_t app_modbus_read(uint8_t id, uint8_t fn, uint16_t addr, uint16_t qty,
                                   uint16_t* regs, uint8_t* exception,
                                   uint8_t* raw, size_t* raw_len);

#ifdef __cplusplus
}
#endif

#endif /* __APP_MODBUS_H__ */
