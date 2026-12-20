/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  theo dõi node ES35-SW phía gateway: nhận gói, đẩy fioc/<node_id>/{data,status,event}, phát hiện STALE
 ******************************************************************************
**/

#ifndef __APP_NODE_H__
#define __APP_NODE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "app_node_packet.h"

/* gói đo từ node (qua ESP-NOW) hoặc từ task_node ở vai trò standalone */
extern void app_node_on_packet(const node_packet_t* pkt);

/* gọi mỗi giây: node im quá 10 s thì báo offline và gửi data với st = STALE */
extern void app_node_tick(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_NODE_H__ */
