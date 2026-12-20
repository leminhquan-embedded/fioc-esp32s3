/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  Modbus RTU: CRC16, dựng yêu cầu đọc, kiểm phản hồi (không phụ thuộc phần cứng)
 ******************************************************************************
**/

#ifndef __MODBUS_RTU_H__
#define __MODBUS_RTU_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/* thư viện thuần C: không include header nào của ESP-IDF (docs/ARCHITECTURE.md mục 4) */

#define MODBUS_READ_REQ_LEN             (8)     /* id, fn, addr(2), qty(2), crc(2) */
#define MODBUS_MAX_READ_QTY             (16)    /* số thanh ghi tối đa một lần đọc */
#define MODBUS_READ_RSP_LEN(qty)        ((size_t)(5 + 2 * (qty)))   /* id, fn, byte count, 2*qty, crc(2) */

typedef enum {
    MODBUS_OK = 0,
    MODBUS_ERR_TIMEOUT,         /* không nhận được byte nào */
    MODBUS_ERR_SHORT,           /* nhận thiếu byte */
    MODBUS_ERR_CRC,
    MODBUS_ERR_ID,              /* phản hồi của slave khác */
    MODBUS_ERR_FUNCTION,        /* sai function code */
    MODBUS_ERR_LENGTH,          /* byte count không khớp số thanh ghi đã hỏi */
    MODBUS_ERR_EXCEPTION,       /* slave trả exception, mã nằm ở *exception */
    MODBUS_ERR_ARG,
} modbus_err_t;

/* CRC16 Modbus (đa thức 0xA001, khởi tạo 0xFFFF). Khi gắn vào khung, byte thấp đi trước. */
extern uint16_t modbus_crc16(const uint8_t* data, size_t len);

/* Dựng yêu cầu đọc function 03 (holding) hoặc 04 (input), địa chỉ thanh ghi tính từ 0.
 * out cần ít nhất MODBUS_READ_REQ_LEN byte. Trả độ dài (8) hoặc 0 nếu tham số sai. */
extern size_t modbus_build_read(uint8_t* out, uint8_t id, uint8_t fn, uint16_t addr, uint16_t qty);

/* Kiểm và giải mã phản hồi đọc. regs có chỗ cho qty phần tử, mỗi thanh ghi ghép từ 2 byte (byte cao trước).
 * Khi slave trả exception thì trả MODBUS_ERR_EXCEPTION và đặt *exception (có thể NULL). */
extern modbus_err_t modbus_parse_read(const uint8_t* rsp, size_t len, uint8_t id, uint8_t fn,
                                      uint16_t qty, uint16_t* regs, uint8_t* exception);

extern const char* modbus_err_str(modbus_err_t err);

#ifdef __cplusplus
}
#endif

#endif /* __MODBUS_RTU_H__ */
