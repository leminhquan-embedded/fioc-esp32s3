/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  Field I/O: tên trạng thái / điểm và đóng gói JSON data / event cho MQTT
 ******************************************************************************
**/

#include "app_fio.h"

#include <stdarg.h>
#include <stdio.h>

#include "app_time.h"

const char* fio_status_str(fio_status_t st) {
    switch (st) {
    case FIO_ST_OK:             return "OK";
    case FIO_ST_NOT_READY:      return "NOT_READY";
    case FIO_ST_UNDER_RANGE:    return "UNDER_RANGE";
    case FIO_ST_OVER_RANGE:     return "OVER_RANGE";
    case FIO_ST_OPEN_WIRE:      return "OPEN_WIRE";
    case FIO_ST_SHORT:          return "SHORT";
    case FIO_ST_OVERLOAD:       return "OVERLOAD";
    case FIO_ST_OPEN_LOAD:      return "OPEN_LOAD";
    case FIO_ST_COMM_ERROR:     return "COMM_ERROR";
    default:                    return "?";
    }
}

const char* fio_pt_name(fio_pt_t pt) {
    static const char* const names[FIO_PT_COUNT] = { "AI1", "AI2", "DI1", "DI2", "DO1", "DO2" };
    return (pt < FIO_PT_COUNT) ? names[pt] : "?";
}

const char* fio_src_str(fio_src_t src) {
    switch (src) {
    case FIO_SRC_MQTT:      return "mqtt";
    case FIO_SRC_FAILSAFE:  return "failsafe";
    default:                return "local";
    }
}

const char* fio_cmd_res_str(fio_cmd_res_t r) {
    switch (r) {
    case FIO_CMD_OK:        return "OK";
    case FIO_CMD_NOCHANGE:  return "không đổi";
    case FIO_CMD_LOCKED:    return "đang khóa lỗi, cần reset";
    case FIO_CMD_BAD_CH:    return "sai kênh";
    case FIO_CMD_READBACK:  return "đọc lại chân IN sai";
    default:                return "?";
    }
}

/* snprintf nối đuôi, trả false khi tràn buffer */
static bool append(char* buf, size_t size, size_t* off, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + *off, size - *off, fmt, ap);
    va_end(ap);

    if (n < 0 || (size_t)n >= size - *off) {
        return false;
    }
    *off += (size_t)n;
    return true;
}

/* t: giờ thật (ms UTC) nếu đã đồng bộ SNTP (tv = true), không thì ms từ lúc boot (tv = false). D-FW08 */
static void stamp(int64_t uptime_ms, long long* t, bool* tv) {
    int64_t unix_ms = 0;
    *tv = app_time_uptime_to_unix_ms(uptime_ms, &unix_ms);
    *t = (long long)(*tv ? unix_ms : uptime_ms);
}

/* data: 6 điểm AI1 AI2 DI1 DI2 DO1 DO2, mỗi điểm {v, st, seq, t, tv}. AI v là mA (3 số lẻ), null khi chưa có số. */
int app_fio_pack_data(char* buf, size_t size, const fio_image_t* img, uint32_t seq) {
    size_t off = 0;
    bool ok = append(buf, size, &off, "{");

    for (int i = 0; i < FIO_PT_COUNT && ok; i++) {
        const fio_point_t* p = &img->pt[i];
        char v[16] = "null";
        if (p->has_v) {
            if (i <= FIO_PT_AI2) {
                snprintf(v, sizeof(v), "%.3f", (double)p->v);
            }
            else {
                snprintf(v, sizeof(v), "%d", p->v > 0.5f ? 1 : 0);
            }
        }

        long long t;
        bool tv;
        stamp(p->t_ms, &t, &tv);
        ok = append(buf, size, &off, "%s\"%s\":{\"v\":%s,\"st\":\"%s\",\"seq\":%lu,\"t\":%lld,\"tv\":%s}",
                    (i == 0) ? "" : ",", fio_pt_name((fio_pt_t)i), v, fio_status_str(p->st),
                    (unsigned long)seq, t, tv ? "true" : "false");
    }

    ok = ok && append(buf, size, &off, "}");
    return ok ? (int)off : -1;
}

/*
 * event:
 *   DI     {"type":"di","ch":1,"on":true,"t":..,"tv":..}
 *   DO     {"type":"do","ch":1,"on":true,"src":"mqtt|local|failsafe","t":..,"tv":..}
 *   STATUS {"type":"status","pt":"AI1","st":"OPEN_WIRE","t":..,"tv":..}
 */
int app_fio_pack_event(char* buf, size_t size, const fio_event_t* e) {
    long long t;
    bool tv;
    stamp(e->t_ms, &t, &tv);
    const char* tvs = tv ? "true" : "false";
    int n;

    switch (e->kind) {
    case FIO_EV_DI:
        n = snprintf(buf, size, "{\"type\":\"di\",\"ch\":%d,\"on\":%s,\"t\":%lld,\"tv\":%s}",
                     e->pt - FIO_PT_DI1 + 1, e->on ? "true" : "false", t, tvs);
        break;
    case FIO_EV_DO:
        n = snprintf(buf, size, "{\"type\":\"do\",\"ch\":%d,\"on\":%s,\"src\":\"%s\",\"t\":%lld,\"tv\":%s}",
                     e->pt - FIO_PT_DO1 + 1, e->on ? "true" : "false", fio_src_str(e->src), t, tvs);
        break;
    default:
        n = snprintf(buf, size, "{\"type\":\"status\",\"pt\":\"%s\",\"st\":\"%s\",\"t\":%lld,\"tv\":%s}",
                     fio_pt_name(e->pt), fio_status_str(e->st), t, tvs);
        break;
    }
    return (n > 0 && (size_t)n < size) ? n : -1;
}
