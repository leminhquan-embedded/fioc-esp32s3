/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  RS485 qua module TTL-RS485 tự đổi chiều (UART thường, không có DE)
 ******************************************************************************
**/

#ifndef __RS485_H__
#define __RS485_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

/* 8N1. Gọi sớm để chân TX giữ mức nghỉ 1, module không phát rác lên bus. */
extern esp_err_t rs485_init(uint32_t baud);

/* trả số byte đã đưa vào bộ đệm phát, hoặc -1 */
extern int rs485_write(const uint8_t* data, size_t len);

/* trả số byte nhận được trong timeout_ms, hoặc -1 */
extern int rs485_read(uint8_t* buf, size_t len, uint32_t timeout_ms);

/* bỏ hết byte đang nằm trong bộ đệm nhận (gọi trước khi gửi yêu cầu mới) */
extern void rs485_flush_rx(void);

#ifdef __cplusplus
}
#endif

#endif /* __RS485_H__ */
