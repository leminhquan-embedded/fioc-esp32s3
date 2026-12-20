/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  lệnh console cho Field I/O: do, ai, fio (đi qua app_fio, không gọi thẳng driver)
 ******************************************************************************
**/

#include "shell.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "app_cfg.h"
#include "app_fio.h"
#include "task_fio.h"

static fio_image_t s_img;      /* static: bản sao image khá lớn, không để trên stack console */

/*****************************************************************************
 * do
 *****************************************************************************/
static int cmd_do(int argc, char** argv) {
    if (argc == 3) {
        int ch = atoi(argv[1]);
        fio_do_op_t op;
        if (!strcasecmp(argv[2], "on") || !strcmp(argv[2], "1")) {
            op = FIO_DO_ON;
        }
        else if (!strcasecmp(argv[2], "off") || !strcmp(argv[2], "0")) {
            op = FIO_DO_OFF;
        }
        else if (!strcasecmp(argv[2], "reset")) {
            op = FIO_DO_RESET;
        }
        else {
            printf("cú pháp: do <1|2> <on|off|reset>\n");
            return 1;
        }
        fio_cmd_res_t r = app_fio_do_command(ch, op, FIO_SRC_LOCAL);
        printf("DO%d %s: %s\n", ch, argv[2], fio_cmd_res_str(r));
        if (r == FIO_CMD_BAD_CH) {
            return 1;
        }
    }
    else if (argc != 1) {
        printf("cú pháp: do [<1|2> <on|off|reset>]\n");
        return 1;
    }

    app_fio_get_image(&s_img);
    for (int i = 0; i < 2; i++) {
        const fio_point_t* p = &s_img.pt[FIO_PT_DO1 + i];
        printf("DO%d: %-5s  lệnh cuối từ %-8s  st %-9s  số lần khóa lỗi %lu\n", i + 1,
               do_state_str(s_img.do_state[i]), fio_src_str(s_img.do_src[i]), fio_status_str(p->st),
               (unsigned long)s_img.do_faults[i]);
    }
    return 0;
}

/*****************************************************************************
 * ai
 *****************************************************************************/
static int ai_cal(int argc, char** argv) {
    int ch = atoi(argv[2]);
    if (ch < 1 || ch > 2) {
        printf("kênh phải là 1 hoặc 2\n");
        return 1;
    }

    esp_err_t err;
    if (argc == 4 && !strcmp(argv[3], "reset")) {
        err = app_fio_ai_cal_reset(ch);
    }
    else if (argc == 5 && (!strcmp(argv[3], "lo") || !strcmp(argv[3], "hi"))) {
        err = app_fio_ai_cal_point(ch, !strcmp(argv[3], "hi"), strtof(argv[4], NULL));
    }
    else {
        printf("cú pháp: ai cal <1|2> lo <mA chuẩn> | hi <mA chuẩn> | reset\n");
        return 1;
    }

    if (err == ESP_ERR_INVALID_STATE) {
        printf("chưa có mẫu, hoặc phải ghi điểm lo trước điểm hi\n");
    }
    else if (err == ESP_ERR_INVALID_ARG) {
        printf("hai điểm không hợp lệ (cách nhau < 4 mA hoặc hệ số lệch > 20%%): làm lại từ điểm lo\n");
    }
    else if (err != ESP_OK) {
        printf("lỗi: %s\n", esp_err_to_name(err));
    }
    else {
        float g, o;
        app_fio_ai_cal_get(ch, &g, &o);
        printf("AI%d: đã ghi. Hệ số hiện tại gain %.5f offset %.4f mA\n", ch, (double)g, (double)o);
    }
    return (err == ESP_OK) ? 0 : 1;
}

static int cmd_ai(int argc, char** argv) {
    if (argc >= 4 && !strcmp(argv[1], "cal")) {
        return ai_cal(argc, argv);
    }
    if (argc != 1) {
        printf("cú pháp: ai | ai cal <1|2> lo <mA> | hi <mA> | reset\n");
        return 1;
    }

    app_fio_get_image(&s_img);
    printf("ADS1115: %s, RDY không báo %lu lần\n", s_img.ads_ok ? "OK" : "KHÔNG TRẢ LỜI", (unsigned long)s_img.ai_rdy_timeout);
    for (int i = 0; i < 2; i++) {
        const fio_point_t* p = &s_img.pt[FIO_PT_AI1 + i];
        float g, o;
        app_fio_ai_cal_get(i + 1, &g, &o);
        printf("AI%d: ", i + 1);
        if (p->has_v) {
            printf("%7.3f mA (chưa hiệu chuẩn %7.3f, raw %6d)", (double)p->v, (double)s_img.ai_ma_uncal[i], s_img.ai_raw[i]);
        }
        else {
            printf("    --- mA");
        }
        printf("  st %-11s mẫu %lu, lỗi %lu, gain %.4f off %.3f\n", fio_status_str(p->st),
               (unsigned long)s_img.ai_samples[i], (unsigned long)s_img.ai_comm_err[i], (double)g, (double)o);
    }
    return 0;
}

/*****************************************************************************
 * fio: tổng quan, cấu hình, đo chu kỳ
 *****************************************************************************/
static const char* const s_fio_keys[] = {
    APP_CFG_KEY_DI_DEB, APP_CFG_KEY_AI_FILT, APP_CFG_KEY_DO_OL, APP_CFG_KEY_DO_FS_S, "do1_fs", "do2_fs",
};

static int cmd_fio(int argc, char** argv) {
    if (argc == 4 && !strcmp(argv[1], "set")) {
        for (size_t i = 0; i < sizeof(s_fio_keys) / sizeof(s_fio_keys[0]); i++) {
            if (!strcmp(argv[2], s_fio_keys[i])) {
                return shell_save_cfg(APP_CFG_NS_FIO, argv[2], argv[3], argv[2]);
            }
        }
        printf("khóa không hợp lệ\n");
        return 1;
    }
    if (argc == 2 && !strcmp(argv[1], "reset")) {
        task_fio_stats_reset();
        printf("đã xóa thống kê chu kỳ\n");
        return 0;
    }
    if (argc != 1) {
        printf("cú pháp: fio | fio set <khóa> <giá trị> | fio reset\n");
        return 1;
    }

    app_fio_get_image(&s_img);
    for (int i = 0; i < FIO_PT_COUNT; i++) {
        const fio_point_t* p = &s_img.pt[i];
        printf("  %s  v=", fio_pt_name((fio_pt_t)i));
        if (p->has_v) {
            printf((i <= FIO_PT_AI2) ? "%-8.3f" : "%-8.0f", (double)p->v);
        }
        else {
            printf("%-8s", "null");
        }
        printf(" st=%s\n", fio_status_str(p->st));
    }
    printf("DI đếm sườn lên: %lu / %lu; sự kiện bị bỏ: %lu\n", (unsigned long)s_img.di_count[0],
           (unsigned long)s_img.di_count[1], (unsigned long)s_img.ev_dropped);

    uint32_t pmax, bmax, over;
    task_fio_stats(&pmax, &bmax, &over);
    printf("task_fio: chu kỳ lớn nhất %lu us (đặt 10000), xử lý lâu nhất %lu us, trễ nhịp %lu lần\n",
           (unsigned long)pmax, (unsigned long)bmax, (unsigned long)over);

    printf("cấu hình (namespace fio, đổi bằng `fio set`, cần reboot):\n");
    for (size_t i = 0; i < sizeof(s_fio_keys) / sizeof(s_fio_keys[0]); i++) {
        char v[16];
        app_cfg_get_str(APP_CFG_NS_FIO, s_fio_keys[i], v, sizeof(v), "(mặc định)");
        printf("  %-8s %s\n", s_fio_keys[i], v);
    }
    return 0;
}

static const esp_console_cmd_t s_cmds[] = {
    { .command = "do",  .help = "Trạng thái DO (FSM); bật / tắt / xóa khóa lỗi", .hint = "[<1|2> <on|off|reset>]", .func = cmd_do },
    { .command = "ai",  .help = "AI 4-20 mA (ADS1115); hiệu chuẩn 2 điểm", .hint = "[cal <1|2> lo|hi <mA> | reset]", .func = cmd_ai },
    { .command = "fio", .help = "Process image, cấu hình Field I/O, chu kỳ task_fio", .hint = "[set <khóa> <giá trị> | reset]", .func = cmd_fio },
};

esp_err_t shell_fio_register(void) {
    return shell_register_table(s_cmds, sizeof(s_cmds) / sizeof(s_cmds[0]));
}
