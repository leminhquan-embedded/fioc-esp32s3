/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  xử lý lệnh MQTT {"id","op":"do_set","ch","on"} và trả ack
 ******************************************************************************
**/

#include "app_cmd.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp_log.h"

#include "app_cfg.h"
#include "app_fio.h"
#include "app_mqtt.h"

static const char* TAG = "app_cmd";

#define CMD_ID_MAX                      (32)    /* độ dài tối đa của "id" */

/* ack: id đã được kiểm ký tự (app_cfg_name_valid) nên chép thẳng vào JSON mà không cần escape */
static void send_ack(const char* id, const char* result, const char* reason) {
    char buf[128];
    int n;
    if (reason != NULL) {
        n = snprintf(buf, sizeof(buf), "{\"id\":\"%s\",\"result\":\"%s\",\"reason\":\"%s\"}", id, result, reason);
    }
    else {
        n = snprintf(buf, sizeof(buf), "{\"id\":\"%s\",\"result\":\"%s\"}", id, result);
    }
    if (n <= 0 || (size_t)n >= sizeof(buf)) {
        return;
    }
    ESP_LOGI(TAG, "ack %s", buf);
    app_mqtt_publish(NULL, "ack", buf, n, 1, false);
}

/* event "do" do app_fio tự đẩy vào hàng đợi sự kiện, task_cloud gửi đi; ở đây chỉ trả ack */
static void ack_result(const char* id, fio_cmd_res_t r) {
    switch (r) {
    case FIO_CMD_OK:
    case FIO_CMD_NOCHANGE:  send_ack(id, "ok", NULL); break;
    case FIO_CMD_LOCKED:    send_ack(id, "rejected", "fault latched"); break;
    case FIO_CMD_BAD_CH:    send_ack(id, "rejected", "bad ch"); break;
    default:                send_ack(id, "error", "readback"); break;
    }
}

/* cJSON dùng heap, nhưng cmd hiếm, nhỏ, và được giải phóng ngay trong hàm này. */
void app_cmd_handle(const char* data, size_t len, bool overflow) {
    if (overflow) {
        send_ack("", "error", "bad json");
        return;
    }

    cJSON* root = cJSON_ParseWithLength(data, len);
    if (root == NULL) {
        send_ack("", "error", "bad json");
        return;
    }

    const cJSON* j_id = cJSON_GetObjectItemCaseSensitive(root, "id");
    const cJSON* j_op = cJSON_GetObjectItemCaseSensitive(root, "op");
    const cJSON* j_ch = cJSON_GetObjectItemCaseSensitive(root, "ch");
    const cJSON* j_on = cJSON_GetObjectItemCaseSensitive(root, "on");

    if (!cJSON_IsString(j_id) || !app_cfg_name_valid(j_id->valuestring, CMD_ID_MAX)) {
        send_ack("", "error", "bad id");
    }
    else if (!cJSON_IsString(j_op) || (strcmp(j_op->valuestring, "do_set") != 0 && strcmp(j_op->valuestring, "do_reset") != 0)) {
        send_ack(j_id->valuestring, "rejected", "unsupported op");
    }
    else if (!cJSON_IsNumber(j_ch) || (j_ch->valuedouble != 1 && j_ch->valuedouble != 2)) {
        send_ack(j_id->valuestring, "rejected", "bad ch");
    }
    else if (strcmp(j_op->valuestring, "do_reset") == 0) {
        ack_result(j_id->valuestring, app_fio_do_command((int)j_ch->valuedouble, FIO_DO_RESET, FIO_SRC_MQTT));
    }
    else if (!cJSON_IsBool(j_on)) {
        send_ack(j_id->valuestring, "rejected", "bad on");
    }
    else {
        fio_do_op_t op = cJSON_IsTrue(j_on) ? FIO_DO_ON : FIO_DO_OFF;
        ack_result(j_id->valuestring, app_fio_do_command((int)j_ch->valuedouble, op, FIO_SRC_MQTT));
    }

    cJSON_Delete(root);
}
