/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  Modbus RTU: CRC16, dựng yêu cầu đọc, kiểm phản hồi (không phụ thuộc phần cứng)
 ******************************************************************************
**/

#include "modbus_rtu.h"

uint16_t modbus_crc16(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;

    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            if (crc & 1) {
                crc = (uint16_t)((crc >> 1) ^ 0xA001);
            }
            else {
                crc >>= 1;
            }
        }
    }
    return crc;
}

size_t modbus_build_read(uint8_t* out, uint8_t id, uint8_t fn, uint16_t addr, uint16_t qty) {
    if (out == NULL || (fn != 3 && fn != 4) || qty == 0 || qty > MODBUS_MAX_READ_QTY) {
        return 0;
    }

    out[0] = id;
    out[1] = fn;
    out[2] = (uint8_t)(addr >> 8);
    out[3] = (uint8_t)(addr & 0xFF);
    out[4] = (uint8_t)(qty >> 8);
    out[5] = (uint8_t)(qty & 0xFF);

    uint16_t crc = modbus_crc16(out, 6);
    out[6] = (uint8_t)(crc & 0xFF);         /* CRC: byte thấp đi trước */
    out[7] = (uint8_t)(crc >> 8);
    return MODBUS_READ_REQ_LEN;
}

modbus_err_t modbus_parse_read(const uint8_t* rsp, size_t len, uint8_t id, uint8_t fn,
                               uint16_t qty, uint16_t* regs, uint8_t* exception) {
    if (rsp == NULL || regs == NULL || qty == 0 || qty > MODBUS_MAX_READ_QTY) {
        return MODBUS_ERR_ARG;
    }
    if (len == 0) {
        return MODBUS_ERR_TIMEOUT;
    }
    /* exception dài 5 byte: id, fn|0x80, mã, crc(2). Phản hồi bình thường dài hơn. */
    if (len < 5) {
        return MODBUS_ERR_SHORT;
    }

    /* kiểm CRC trước: khung hỏng thì mọi trường khác đều không tin được */
    uint16_t crc_calc = modbus_crc16(rsp, len - 2);
    uint16_t crc_rx = (uint16_t)(rsp[len - 2] | (rsp[len - 1] << 8));
    if (crc_calc != crc_rx) {
        return MODBUS_ERR_CRC;
    }

    if (rsp[0] != id) {
        return MODBUS_ERR_ID;
    }

    if (rsp[1] == (uint8_t)(fn | 0x80)) {
        if (exception != NULL) {
            *exception = rsp[2];
        }
        return MODBUS_ERR_EXCEPTION;
    }
    if (rsp[1] != fn) {
        return MODBUS_ERR_FUNCTION;
    }

    if (rsp[2] != 2 * qty || len != MODBUS_READ_RSP_LEN(qty)) {
        return MODBUS_ERR_LENGTH;
    }

    for (uint16_t i = 0; i < qty; i++) {
        regs[i] = (uint16_t)((rsp[3 + 2 * i] << 8) | rsp[4 + 2 * i]);      /* byte cao trước */
    }
    return MODBUS_OK;
}

const char* modbus_err_str(modbus_err_t err) {
    switch (err) {
    case MODBUS_OK:             return "OK";
    case MODBUS_ERR_TIMEOUT:    return "TIMEOUT (không có phản hồi)";
    case MODBUS_ERR_SHORT:      return "SHORT (thiếu byte)";
    case MODBUS_ERR_CRC:        return "CRC sai";
    case MODBUS_ERR_ID:         return "ID khác";
    case MODBUS_ERR_FUNCTION:   return "FUNCTION sai";
    case MODBUS_ERR_LENGTH:     return "LENGTH sai";
    case MODBUS_ERR_EXCEPTION:  return "EXCEPTION từ slave";
    default:                    return "ARG sai";
    }
}
