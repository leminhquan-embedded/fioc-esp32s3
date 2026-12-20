/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  thông tin ứng dụng FIOC (Field I/O Controller, ĐA2)
 ******************************************************************************
**/

#ifndef __APP_H__
#define __APP_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Phiên bản lấy từ PROJECT_VER trong CMakeLists.txt gốc (esp_app_get_description()).
 * Enum signal toàn hệ thống sẽ đặt ở đây khi chép rk. */
#define APP_TITLE           "FIOC-ESP32-S3"
#define APP_RS485_BAUD      (9600)

#ifdef __cplusplus
}
#endif

#endif /* __APP_H__ */
