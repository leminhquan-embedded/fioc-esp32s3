/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  giờ thật qua SNTP (board v2 không có RTC, D-FW08); đổi ms từ lúc boot ra giờ UTC
 ******************************************************************************
**/

#ifndef __APP_TIME_H__
#define __APP_TIME_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* gọi mỗi 100 ms (task_cloud): khi có đường mạng lần đầu thì khởi động SNTP (server trong NVS, khóa sntp_srv) */
extern void app_time_tick(void);

/* đã đồng bộ SNTP ít nhất một lần từ lúc boot */
extern bool app_time_valid(void);

/* đổi ms từ lúc boot ra ms UTC. Trả false (out không đổi) khi chưa đồng bộ. */
extern bool app_time_uptime_to_unix_ms(int64_t uptime_ms, int64_t* unix_ms);

/* "2026-12-14 08:30:00 UTC" hoặc "chưa đồng bộ" */
extern void app_time_str(char* out, size_t out_size);

#ifdef __cplusplus
}
#endif

#endif /* __APP_TIME_H__ */
