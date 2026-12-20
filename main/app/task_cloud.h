/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   08/12/2026
 * @brief:  task cloud: nhịp 100 ms, nhận cmd và gói node từ queue, đẩy data / event lên MQTT
 ******************************************************************************
**/

#ifndef __TASK_CLOUD_H__
#define __TASK_CLOUD_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "app_node_packet.h"

extern void task_cloud_handler(void* argv);

/* Đưa một gói đo của node (đã qua kiểm) cho task_cloud. Gọi được từ task khác hoặc từ callback ESP-NOW;
 * không chờ. Bỏ gói nếu hàng đợi đầy hoặc task_cloud chưa chạy. */
extern void task_cloud_post_packet(const node_packet_t* pkt);

#ifdef __cplusplus
}
#endif

#endif /* __TASK_CLOUD_H__ */
