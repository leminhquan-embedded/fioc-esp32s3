/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  gói dữ liệu node -> gateway (ESP-NOW), cũng là dạng dữ liệu node đưa cho task_cloud
 ******************************************************************************
**/

#ifndef __APP_NODE_PACKET_H__
#define __APP_NODE_PACKET_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define NODE_PACKET_MAGIC               (0xF10C)
#define NODE_PACKET_VER                 (2)
#define NODE_PACKET_ID_LEN              (8)     /* node_id tối đa 8 ký tự, trường không bắt buộc có '\0' ở cuối */
#define NODE_PACKET_AI_COUNT            (2)


/* trạng thái của phép đo trong gói */
typedef enum {
    NODE_ST_OK = 0,
    NODE_ST_COMM_ERROR = 1,     /* không đọc được cảm biến: timeout, sai CRC, exception */
} node_st_t;

/*
 * Cả hai đầu là ESP32-S3 (cùng little-endian), nên gửi thẳng struct, không đổi thứ tự byte.
 * Nhiệt độ, độ ẩm là số nguyên x10 đúng như cảm biến trả về (không bịa thêm độ phân giải):
 * temp_x10 = 255 là 25.5 độ C, hum_x10 = 602 là 60.2 %RH. Chỉ có nghĩa khi st = NODE_ST_OK.
 */
typedef struct __attribute__((packed)) {
    uint16_t magic;                         /* NODE_PACKET_MAGIC: bỏ gói lạ */
    uint8_t ver;                            /* NODE_PACKET_VER */
    uint8_t st;                             /* node_st_t */
    char node_id[NODE_PACKET_ID_LEN];
    uint32_t seq;                           /* tăng mỗi lần hỏi cảm biến, kể cả khi lỗi */
    uint32_t t_ms;                          /* ms từ lúc node boot (chưa có SNTP) */
    int16_t temp_x10;
    uint16_t hum_x10;
    /* v2: AI 4-20 mA của chính node. st ở trên chỉ nói về ES35 (Modbus), AI có trạng thái riêng. */
    uint8_t ai_st[NODE_PACKET_AI_COUNT];    /* giá trị fio_status_t */
    uint8_t ai_has_v;                       /* bit i = 1: ai_ua[i] có số */
    int32_t ai_ua[NODE_PACKET_AI_COUNT];    /* µA: 12447 = 12.447 mA */
    uint16_t crc16;                         /* CRC16 Modbus của các byte phía trước */
} node_packet_t;

#ifdef __cplusplus
}
#endif

#endif /* __APP_NODE_PACKET_H__ */
