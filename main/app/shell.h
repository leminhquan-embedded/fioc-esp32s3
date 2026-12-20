/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  lệnh console: shell.c đăng ký, mỗi nhóm lệnh một file shell_*.c
 ******************************************************************************
**/

#ifndef __SHELL_H__
#define __SHELL_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

#include "esp_console.h"
#include "esp_err.h"

/*
 * Nhóm lệnh (muốn thêm lệnh: thêm vào bảng s_cmds[] của nhóm phù hợp, hoặc tạo shell_xxx.c mới
 * rồi gọi shell_xxx_register() trong shell_register_commands()):
 *   shell.c       info, pins, tasks, reboot       hệ thống
 *   shell_io.c    di, st, i2cscan, led, rs485     đọc thô phần cứng (bring-up)
 *   shell_fio.c   do, ai, fio                     Field I/O qua app_fio
 *   shell_net.c   net, wifi, mqtt, espnow         mạng
 *   shell_node.c  role, node, mb                  node ES35-SW và Modbus
 */
extern esp_err_t shell_register_commands(void);

extern esp_err_t shell_io_register(void);
extern esp_err_t shell_fio_register(void);
extern esp_err_t shell_net_register(void);
extern esp_err_t shell_node_register(void);

/* đăng ký một bảng lệnh (dùng chung cho các nhóm) */
extern esp_err_t shell_register_table(const esp_console_cmd_t* cmds, size_t count);

/* ghi một khóa cấu hình vào NVS và in kết quả ("đã lưu <label>. Gõ `reboot` để áp dụng."). Trả mã cho lệnh (0 = tốt). */
extern int shell_save_cfg(const char* ns, const char* key, const char* value, const char* label);

#ifdef __cplusplus
}
#endif

#endif /* __SHELL_H__ */
