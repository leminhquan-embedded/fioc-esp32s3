/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  Modbus RTU master tối thiểu: một lần hỏi - đáp qua RS485 (đọc function 03 / 04)
 ******************************************************************************
**/

#include "app_modbus.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "rs485.h"

#define APP_MODBUS_TIMEOUT_MS            (500)   /* tổng thời gian chờ phản hồi */
#define APP_MODBUS_CHUNK_MS              (20)    /* mỗi lần chờ byte mới */

static StaticSemaphore_t s_lock_ctrl;
static SemaphoreHandle_t s_lock = NULL;

esp_err_t app_modbus_init(void) {
    s_lock = xSemaphoreCreateMutexStatic(&s_lock_ctrl);
    return (s_lock != NULL) ? ESP_OK : ESP_FAIL;
}

modbus_err_t app_modbus_read(uint8_t id, uint8_t fn, uint16_t addr, uint16_t qty,
                            uint16_t* regs, uint8_t* exception,
                            uint8_t* raw, size_t* raw_len) {
    uint8_t req[MODBUS_READ_REQ_LEN];
    if (modbus_build_read(req, id, fn, addr, qty) == 0) {
        return MODBUS_ERR_ARG;
    }
    if (s_lock == NULL || xSemaphoreTake(s_lock, pdMS_TO_TICKS(APP_MODBUS_TIMEOUT_MS * 2)) != pdTRUE) {
        return MODBUS_ERR_TIMEOUT;
    }

    uint8_t buf[APP_MODBUS_RAW_MAX];
    size_t n = 0;

    rs485_flush_rx();               /* bỏ byte thừa còn sót từ lần trước */
    rs485_write(req, sizeof(req));

    /* Gom byte cho tới khi đủ một khung, hoặc hết thời gian.
     * Module RS485 lạ có thể dội lại chính yêu cầu vừa gửi [UNKNOWN, chưa đo]: nếu thấy 8 byte đầu
     * trùng yêu cầu thì bỏ chúng đi (off = 8). */
    size_t want = MODBUS_READ_RSP_LEN(qty);
    size_t off = 0;
    for (uint32_t waited = 0; waited < APP_MODBUS_TIMEOUT_MS; waited += APP_MODBUS_CHUNK_MS) {
        int got = rs485_read(buf + n, sizeof(buf) - n, APP_MODBUS_CHUNK_MS);
        if (got > 0) {
            n += (size_t)got;
        }

        off = (n >= sizeof(req) && memcmp(buf, req, sizeof(req)) == 0) ? sizeof(req) : 0;
        size_t have = n - off;
        if (have >= want) {
            break;
        }
        if (have >= 5 && (buf[off + 1] & 0x80)) {       /* exception: chỉ 5 byte */
            break;
        }
        if (n >= sizeof(buf)) {
            break;
        }
    }

    xSemaphoreGive(s_lock);

    if (raw != NULL && raw_len != NULL) {
        *raw_len = n - off;
        memcpy(raw, buf + off, n - off);
    }

    /* chỉ lấy đúng một khung: thừa byte thì cắt bớt, thiếu thì để parse báo lỗi */
    size_t have = n - off;
    if (have > want && !(buf[off + 1] & 0x80)) {
        have = want;
    }
    return modbus_parse_read(buf + off, have, id, fn, qty, regs, exception);
}
