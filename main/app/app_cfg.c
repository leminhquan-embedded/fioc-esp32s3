/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   08/12/2026
 * @brief:  cấu hình dạng chuỗi lưu trong NVS
 ******************************************************************************
**/

#include "app_cfg.h"

#include <string.h>

#include "nvs.h"

esp_err_t app_cfg_get_str(const char* ns, const char* key, char* out, size_t out_size, const char* def) {
    if (out == NULL || out_size == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t h;
    esp_err_t err = nvs_open(ns, NVS_READONLY, &h);
    if (err == ESP_OK) {
        size_t len = out_size;      /* vào: kích thước buffer; ra: độ dài đã đọc, gồm '\0' */
        err = nvs_get_str(h, key, out, &len);
        nvs_close(h);
    }

    /* chưa có namespace hoặc chưa có khóa: dùng mặc định, không phải lỗi */
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        const char* src = (def != NULL) ? def : "";
        if (strlen(src) >= out_size) {
            return ESP_ERR_INVALID_SIZE;
        }
        strcpy(out, src);
        return ESP_OK;
    }

    if (err != ESP_OK) {
        out[0] = '\0';
    }
    return err;
}

esp_err_t app_cfg_set_str(const char* ns, const char* key, const char* value) {
    nvs_handle_t h;
    esp_err_t err = nvs_open(ns, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }

    err = nvs_set_str(h, key, value);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    return err;
}

const char* app_role_str(app_role_t role) {
    switch (role) {
    case APP_ROLE_NODE:         return "node";
    case APP_ROLE_STANDALONE:   return "standalone";
    default:                    return "gateway";
    }
}

app_role_t app_cfg_get_role(void) {
    char s[16];
    app_cfg_get_str(APP_CFG_NS_SYS, APP_CFG_KEY_ROLE, s, sizeof(s), "gateway");

    if (!strcmp(s, "node")) {
        return APP_ROLE_NODE;
    }
    if (!strcmp(s, "standalone")) {
        return APP_ROLE_STANDALONE;
    }
    return APP_ROLE_GATEWAY;
}

bool app_cfg_name_valid(const char* s, size_t max_len) {
    size_t len = strlen(s);
    if (len == 0 || len > max_len) {
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        char c = s[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}
