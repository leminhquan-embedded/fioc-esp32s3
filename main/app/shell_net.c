/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   08/12/2026
 * @brief:  lệnh console cho mạng: net, wifi, mqtt, espnow (cấu hình lưu NVS, có hiệu lực sau reboot)
 ******************************************************************************
**/

#include "shell.h"

#include <stdio.h>
#include <string.h>

#include "app_cfg.h"
#include "app_espnow.h"
#include "app_mqtt.h"
#include "app_net.h"
#include "app_time.h"
#include "app_wifi.h"
#include "sys_cfg.h"

static int cmd_wifi(int argc, char** argv) {
    if (argc >= 3 && argc <= 4 && !strcmp(argv[1], "set")) {
        const char* ssid = argv[2];
        const char* pass = (argc == 4) ? argv[3] : "";
        size_t pass_len = strlen(pass);

        if (strlen(ssid) == 0 || strlen(ssid) >= APP_CFG_SSID_SIZE) {
            printf("SSID phải dài 1..32 ký tự\n");
            return 1;
        }
        if (pass_len != 0 && (pass_len < 8 || pass_len >= APP_CFG_PASS_SIZE)) {
            printf("mật khẩu WPA2 phải dài 8..63 ký tự (bỏ trống nếu mạng mở)\n");
            return 1;
        }

        if (shell_save_cfg(APP_CFG_NS_NET, APP_CFG_KEY_WIFI_SSID, ssid, "SSID") != 0) {
            return 1;
        }
        return shell_save_cfg(APP_CFG_NS_NET, APP_CFG_KEY_WIFI_PASS, pass, "mật khẩu Wi-Fi");
    }

    if (argc != 1) {
        printf("cú pháp: wifi | wifi set <ssid> [mật khẩu]   (dùng dấu \" nếu có khoảng trắng)\n");
        return 1;
    }

    char ssid[APP_CFG_SSID_SIZE];
    char pass[APP_CFG_PASS_SIZE];
    app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_WIFI_SSID, ssid, sizeof(ssid), NULL);
    app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_WIFI_PASS, pass, sizeof(pass), NULL);

    /* không bao giờ in mật khẩu */
    printf("NVS      : SSID \"%s\", mật khẩu %s\n", ssid, pass[0] ? "***" : "(trống)");
    if (!app_wifi_configured()) {
        printf("trạng thái: Wi-Fi chưa bật (lúc boot chưa có SSID). Dùng `wifi set` rồi `reboot`\n");
    }
    else if (app_wifi_has_ip()) {
        char ip[16];
        app_wifi_ip_str(ip, sizeof(ip));
        printf("trạng thái: đã nối, IP %s, RSSI %d dBm\n", ip, app_wifi_rssi());
    }
    else {
        printf("trạng thái: chưa nối được AP (đang thử lại)\n");
    }
    return 0;
}

static int cmd_mqtt(int argc, char** argv) {
    if (argc == 3 && !strcmp(argv[1], "set")) {
        /* chưa hỗ trợ mqtts:// (cần chứng chỉ) */
        if (strncmp(argv[2], "mqtt://", 7) != 0 || strlen(argv[2]) >= APP_CFG_URI_SIZE) {
            printf("mqtt_uri phải dạng mqtt://<IP laptop>:1883\n");
            return 1;
        }
        return shell_save_cfg(APP_CFG_NS_NET, APP_CFG_KEY_MQTT_URI, argv[2], "mqtt_uri");
    }

    if (argc == 3 && !strcmp(argv[1], "id")) {
        if (!app_cfg_name_valid(argv[2], APP_CFG_DEV_ID_SIZE - 1)) {
            printf("dev_id chỉ gồm A-Z a-z 0-9 _ - , dài 1..16 ký tự\n");
            return 1;
        }
        return shell_save_cfg(APP_CFG_NS_SYS, APP_CFG_KEY_DEV_ID, argv[2], "dev_id");
    }

    if (argc != 1) {
        printf("cú pháp: mqtt | mqtt set <mqtt://IP:1883> | mqtt id <dev_id>\n");
        return 1;
    }

    char uri[APP_CFG_URI_SIZE];
    char dev_id[APP_CFG_DEV_ID_SIZE];
    app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_MQTT_URI, uri, sizeof(uri), NULL);
    app_cfg_get_str(APP_CFG_NS_SYS, APP_CFG_KEY_DEV_ID, dev_id, sizeof(dev_id), "dev01");
    uint32_t tx = 0, rx = 0;
    app_mqtt_stats(&tx, &rx);

    printf("NVS      : mqtt_uri \"%s\", dev_id \"%s\"  (topic gốc fioc/%s/)\n", uri, dev_id, dev_id);
    printf("trạng thái: %s, đã gửi %lu, đã nhận cmd %lu\n",
           app_mqtt_connected() ? "đã nối broker" : "chưa nối broker", (unsigned long)tx, (unsigned long)rx);
    return 0;
}

static int cmd_espnow(int argc, char** argv) {
    if (argc == 3 && !strcmp(argv[1], "peer")) {
        if (!app_espnow_mac_valid(argv[2])) {
            printf("MAC phải dạng AA:BB:CC:DD:EE:FF\n");
            return 1;
        }
        return shell_save_cfg(APP_CFG_NS_NET, APP_CFG_KEY_PEER_MAC, argv[2], "peer_mac");
    }

    if (argc != 1) {
        printf("cú pháp: espnow | espnow peer <MAC bên kia>\n");
        return 1;
    }

    char own[18];
    char peer[APP_CFG_MAC_SIZE];
    app_espnow_own_mac_str(own, sizeof(own));
    app_cfg_get_str(APP_CFG_NS_NET, APP_CFG_KEY_PEER_MAC, peer, sizeof(peer), NULL);
    printf("MAC của mình : %s   (đưa cho con kia đặt `espnow peer`)\n", own);
    printf("peer_mac NVS : %s\n", peer[0] ? peer : "(chưa đặt)");
    printf("ESP-NOW      : %s\n", app_espnow_ready() ? "sẵn sàng" : "chưa chạy (cần wifi_ssid, xem `wifi`)");

    app_espnow_stats_t st;
    app_espnow_stats(&st);
    printf("gửi ACK %lu, gửi lỗi %lu | nhận đúng %lu, nhận hỏng %lu, MAC lạ %lu\n", (unsigned long)st.tx_ok,
           (unsigned long)st.tx_fail, (unsigned long)st.rx_ok, (unsigned long)st.rx_bad, (unsigned long)st.rx_foreign);
    return 0;
}

/* net: đường đang dùng, Ethernet, giờ; đặt eth / sntp */
static int cmd_net(int argc, char** argv) {
    if (argc == 3 && !strcmp(argv[1], "eth") && (!strcmp(argv[2], "on") || !strcmp(argv[2], "off"))) {
        return shell_save_cfg(APP_CFG_NS_NET, APP_CFG_KEY_ETH_EN, !strcmp(argv[2], "on") ? "1" : "0", "eth_en");
    }
    if (argc == 3 && !strcmp(argv[1], "back")) {
        return shell_save_cfg(APP_CFG_NS_NET, APP_CFG_KEY_ETH_BACK_S, argv[2], "eth_back_s");
    }
    if (argc == 3 && !strcmp(argv[1], "sntp")) {
        return shell_save_cfg(APP_CFG_NS_NET, APP_CFG_KEY_SNTP, argv[2], "sntp_srv");
    }
    if (argc != 1) {
        printf("cú pháp: net | net eth <on|off> | net back <giây> | net sntp <server>\n");
        return 1;
    }

    app_net_info_t ni;
    app_net_info(&ni);
    char ip[16];
    app_net_ip_str(ip, sizeof(ip));
    char ifname[8] = "-";
    app_net_ifname(ifname, sizeof(ifname));
    char t[40];
    app_time_str(t, sizeof(t));

    printf("đang dùng : %s (%s), IP %s\n", app_net_path_str(app_net_path()), ifname, ip);
    printf("đổi đường : %lu lần, lần cuối ở %lld ms từ lúc boot (bây giờ %lld)\n", (unsigned long)ni.path_changes,
           (long long)ni.last_change_ms, (long long)sys_uptime_ms());
    if (ni.eth_present) {
        printf("Ethernet  : W5500 OK, link %s, IP %s\n", ni.eth_link ? "UP" : "down", ni.eth_has_ip ? ni.eth_ip : "chưa có");
    }
    else {
        printf("Ethernet  : không dùng (W5500 không trả lời hoặc eth_en = 0)\n");
    }
    if (app_wifi_configured()) {
        char wip[16];
        app_wifi_ip_str(wip, sizeof(wip));
        printf("Wi-Fi     : %s, IP %s, RSSI %d dBm\n", app_wifi_has_ip() ? "đã nối" : "chưa nối", wip, app_wifi_rssi());
    }
    else {
        printf("Wi-Fi     : chưa bật (chưa có SSID)\n");
    }
    printf("giờ       : %s\n", t);
    return 0;
}

static const esp_console_cmd_t s_cmds[] = {
    { .command = "net",     .help = "Đường mạng đang dùng, Ethernet, giờ SNTP; bật/tắt Ethernet", .hint = "[eth <on|off> | back <s> | sntp <server>]", .func = cmd_net },
    { .command = "wifi",    .help = "Xem / đặt SSID và mật khẩu Wi-Fi (lưu NVS, cần reboot)", .hint = "[set <ssid> [mật khẩu]]", .func = cmd_wifi },
    { .command = "mqtt",    .help = "Xem / đặt địa chỉ broker và mã thiết bị (lưu NVS, cần reboot)", .hint = "[set <uri> | id <dev_id>]", .func = cmd_mqtt },
    { .command = "espnow",  .help = "Xem MAC, đặt MAC bên kia, thống kê ESP-NOW", .hint = "[peer <MAC>]", .func = cmd_espnow },
};

esp_err_t shell_net_register(void) {
    return shell_register_table(s_cmds, sizeof(s_cmds) / sizeof(s_cmds[0]));
}
