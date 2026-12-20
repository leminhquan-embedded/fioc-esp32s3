/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  xử lý lệnh MQTT {"id","op":"do_set|do_reset","ch"[,"on"]} và trả ack
 ******************************************************************************
**/

#ifndef __APP_CMD_H__
#define __APP_CMD_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

/*
 * Xử lý một cmd (docs/ARCHITECTURE.md mục 7.5) rồi publish ack:
 *   {"id":"..","result":"ok|rejected|error"[,"reason":".."]}
 * Chạy trong task_cloud, không gọi từ task của esp-mqtt.
 * overflow = true: cmd dài quá giới hạn (data/len không dùng) -> ack error "bad json".
 */
extern void app_cmd_handle(const char* data, size_t len, bool overflow);

#ifdef __cplusplus
}
#endif

#endif /* __APP_CMD_H__ */
