/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  task node: đọc cảm biến ES35-SW (Modbus RTU qua RS485), gửi ESP-NOW hoặc đưa cho task_cloud
 ******************************************************************************
**/

#ifndef __TASK_NODE_H__
#define __TASK_NODE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "modbus_rtu.h"
#include "app_node_packet.h"

extern void task_node_handler(void* argv);

/* lần hỏi gần nhất (cho lệnh `node`): gói, kết quả Modbus, số lần lỗi liên tiếp. Trả false nếu chưa hỏi lần nào. */
extern bool task_node_last(node_packet_t* pkt, modbus_err_t* err, uint32_t* fail_streak);

#ifdef __cplusplus
}
#endif

#endif /* __TASK_NODE_H__ */
