/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  lệnh console cho node ES35-SW: role, node, mb (docs/NODE_GATEWAY_PLAN.md)
 ******************************************************************************
**/

#include "shell.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_cfg.h"
#include "app_modbus.h"
#include "app_fio.h"
#include "task_node.h"

static int cmd_role(int argc, char** argv) {
    if (argc == 2) {
        const char* r = argv[1];
        if (strcmp(r, "node") && strcmp(r, "gateway") && strcmp(r, "standalone")) {
            printf("vai trò phải là node, gateway hoặc standalone\n");
            return 1;
        }
        return shell_save_cfg(APP_CFG_NS_SYS, APP_CFG_KEY_ROLE, r, "vai trò");
    }

    if (argc != 1) {
        printf("cú pháp: role [node|gateway|standalone]\n");
        return 1;
    }

    printf("vai trò   : %s\n", app_role_str(app_cfg_get_role()));
    printf("  gateway    nhận gói ESP-NOW của node, đẩy lên MQTT\n");
    printf("  node       đọc ES35-SW qua RS485, gửi ESP-NOW, không dùng MQTT\n");
    printf("  standalone đọc ES35-SW và tự đẩy lên MQTT, không cần ESP-NOW\n");
    return 0;
}

static int cmd_node(int argc, char** argv) {
    if (argc == 3 && !strcmp(argv[1], "name")) {
        if (!app_cfg_name_valid(argv[2], NODE_PACKET_ID_LEN)) {
            printf("tên node chỉ gồm A-Z a-z 0-9 _ - , dài 1..8 ký tự\n");
            return 1;
        }
        return shell_save_cfg(APP_CFG_NS_SYS, APP_CFG_KEY_NODE_ID, argv[2], "tên node");
    }

    if (argc == 3 && !strcmp(argv[1], "mbid")) {
        int id = atoi(argv[2]);
        if (id < 1 || id > 247) {
            printf("địa chỉ Modbus phải từ 1 đến 247\n");
            return 1;
        }
        return shell_save_cfg(APP_CFG_NS_SYS, APP_CFG_KEY_MB_ID, argv[2], "địa chỉ Modbus");
    }

    if (argc != 1) {
        printf("cú pháp: node | node name <tên> | node mbid <1..247>\n");
        return 1;
    }

    char name[APP_CFG_NODE_ID_SIZE];
    char mbid[8];
    app_cfg_get_str(APP_CFG_NS_SYS, APP_CFG_KEY_NODE_ID, name, sizeof(name), "node01");
    app_cfg_get_str(APP_CFG_NS_SYS, APP_CFG_KEY_MB_ID, mbid, sizeof(mbid), "1");
    printf("NVS      : node_id \"%s\", địa chỉ Modbus %s, vai trò %s\n", name, mbid, app_role_str(app_cfg_get_role()));

    node_packet_t pkt;
    modbus_err_t err;
    uint32_t streak;
    if (!task_node_last(&pkt, &err, &streak)) {
        printf("lần đọc gần nhất: chưa có (task_node chỉ chạy ở vai trò node / standalone)\n");
        return 0;
    }
    printf("lần đọc gần nhất: seq %lu, kết quả %s, lỗi liên tiếp %lu\n",
           (unsigned long)pkt.seq, modbus_err_str(err), (unsigned long)streak);
    if (err == MODBUS_OK) {
        int t = pkt.temp_x10;
        printf("  nhiệt độ %s%d.%d °C, độ ẩm %u.%u %%RH\n", (t < 0) ? "-" : "", abs(t) / 10, abs(t) % 10,
               pkt.hum_x10 / 10, pkt.hum_x10 % 10);
    }

    for (int i = 0; i < NODE_PACKET_AI_COUNT; i++) {
        const char* s = fio_status_str((fio_status_t)pkt.ai_st[i]);
        if (pkt.ai_has_v & (1u << i)) {
            long ua = (long)pkt.ai_ua[i];
            printf("  AI%d %ld.%03ld mA, st %s\n", i + 1, ua / 1000, labs(ua % 1000), s);
        }
        else {
            printf("  AI%d chưa có số, st %s\n", i + 1, s);
        }
    }
    return 0;
}

/* mb read <id> <fn 3|4> <addr> <qty>: hỏi một slave và in byte thô. Dùng để dò bảng thanh ghi của cảm biến. */
static int cmd_mb(int argc, char** argv) {
    if (argc != 6 || strcmp(argv[1], "read") != 0) {
        printf("cú pháp: mb read <id 1..247> <fn 3|4> <địa chỉ thanh ghi> <số thanh ghi 1..16>\n");
        printf("ví dụ ES35-SW (theo tài liệu EPCB, chưa kiểm): mb read 1 3 0 2\n");
        return 1;
    }

    int id = atoi(argv[2]);
    int fn = atoi(argv[3]);
    int addr = atoi(argv[4]);
    int qty = atoi(argv[5]);
    if (id < 1 || id > 247 || (fn != 3 && fn != 4) || addr < 0 || addr > 0xFFFF || qty < 1 || qty > MODBUS_MAX_READ_QTY) {
        printf("tham số sai (id 1..247, fn 3|4, addr 0..65535, qty 1..%d)\n", MODBUS_MAX_READ_QTY);
        return 1;
    }

    uint16_t regs[MODBUS_MAX_READ_QTY] = { 0 };
    uint8_t exc = 0;
    uint8_t raw[APP_MODBUS_RAW_MAX];
    size_t raw_len = 0;
    modbus_err_t err = app_modbus_read((uint8_t)id, (uint8_t)fn, (uint16_t)addr, (uint16_t)qty, regs, &exc, raw, &raw_len);

    printf("nhận %u byte:", (unsigned)raw_len);
    for (size_t i = 0; i < raw_len; i++) {
        printf(" %02X", raw[i]);
    }
    printf("\nkết quả: %s", modbus_err_str(err));
    if (err == MODBUS_ERR_EXCEPTION) {
        printf(" (mã %u)", exc);
    }
    printf("\n");

    if (err == MODBUS_OK) {
        for (int i = 0; i < qty; i++) {
            printf("  thanh ghi %d = %u (0x%04X, có dấu %d)\n", addr + i, regs[i], regs[i], (int16_t)regs[i]);
        }
    }
    return (err == MODBUS_OK) ? 0 : 1;
}

static const esp_console_cmd_t s_cmds[] = {
    { .command = "role",    .help = "Xem / đặt vai trò: node, gateway, standalone (lưu NVS, cần reboot)", .hint = "[node|gateway|standalone]", .func = cmd_role },
    { .command = "node",    .help = "Xem / đặt tên node, địa chỉ Modbus của ES35-SW và lần đọc gần nhất", .hint = "[name <tên> | mbid <n>]", .func = cmd_node },
    { .command = "mb",      .help = "Modbus RTU: đọc thanh ghi của slave trên RS485", .hint = "read <id> <fn> <addr> <qty>", .func = cmd_mb },
};

esp_err_t shell_node_register(void) {
    return shell_register_table(s_cmds, sizeof(s_cmds) / sizeof(s_cmds[0]));
}
