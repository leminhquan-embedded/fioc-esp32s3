# Kế hoạch: dữ liệu thật từ DevKit lên dashboard qua MQTT

Trạng thái: **kế hoạch 08/12/2026, người dùng đã duyệt theo đề xuất (kéo lên DI/ST: có; `status` dạng chữ; SNTP để sau). Đã code xong và build OK ngày 08/12; CHƯA nạp lên DevKit, CHƯA kiểm chứng trên phần cứng.** Đây là phần đầu của M3 (`ARCHITECTURE.md` mục 10): chỉ Wi-Fi + MQTT trên DevKit trần. Ethernet W5500, chọn đường, SNTP, đo thời gian chuyển đường là phần sau của M3, chưa làm ở đây.

## 1. Làm gì, không làm gì

| Làm (lượt này) | Không làm (để sau) |
|---|---|
| Wi-Fi STA; SSID / mật khẩu đặt bằng console, lưu NVS | Ethernet, chuyển đường (D-FW14), SNTP |
| MQTT tới broker trên laptop; `mqtt_uri` đặt bằng console, lưu NVS | `mqtt_user` / `mqtt_pass` (broker đang `allow_anonymous`), MQTTS |
| Publish `data` (1 s), `status` (retained, LWT), `event`; nhận `cmd` `do_set`, trả `ack` | `do_reset`, `get_status`, khóa lỗi DO, failsafe (M2); đệm sự kiện khi mất mạng |
| DI đọc chân thật, DO là chân thật điều khiển bằng `cmd` | AI thật (ADS1115 ở M1): gửi `NOT_READY` |

## 2. File mới / sửa (theo tầng của mentor, D-FW13)

```text
main/app/app_cfg.c/.h     MỚI  đọc / ghi chuỗi cấu hình trong NVS (namespace "net": wifi_ssid, wifi_pass, mqtt_uri;
                               namespace "sys": dev_id, mặc định "dev01"). Chỗ duy nhất gọi API nvs_*
main/app/app_wifi.c/.h    MỚI  Wi-Fi STA: khởi tạo, kết nối lại backoff 1 s -> 30 s, trạng thái (đã có IP chưa, RSSI).
                               KHÔNG phải task: chạy bằng event của esp_event. Sau này task_net (M3) bao nó lại
main/app/task_cloud.c/.h  MỚI  task duy nhất của phần MQTT (đã có trong bảng task, mục 6 ARCHITECTURE)
main/app/task_list.c/.h   SỬA  thêm TASK_CLOUD_ID (prio 3, stack 6 KB, tĩnh)
main/app/app.c            SỬA  thêm app_wifi_init() sau sys_nvs_init(); gọi cấu hình trước khi tạo task
main/app/shell.c          SỬA  lệnh mới: wifi, mqtt (mục 4)
main/CMakeLists.txt       SỬA  thêm file vào SRCS / INCLUDE_DIRS; REQUIRES thêm esp_wifi esp_netif esp_event mqtt json
main/sys/io_cfg.c         SỬA? chờ bạn chọn (câu hỏi 1): kéo lên bên trong chip cho DI1/DI2/ST1/ST2
```

Không động `tools/dashboard`, `20_SOURCES`, `REPO`, `50_HARDWARE`. Không chép code từ `iec-esp32-s3-lite`, không chép `rk`. `esp-mqtt` và `cJSON` có sẵn trong ESP-IDF 5.5.3 (`components/mqtt`, `components/json`) [VERIFIED trên máy].

## 3. `task_cloud`: một vòng, một queue

```text
 esp-mqtt task (của IDF)                       task_cloud (của mình, chu kỳ 100 ms)
 ─────────────────────                         ────────────────────────────────────
 CONNECTED  → subscribe cmd (QoS1)             mỗi 100 ms: đọc DI, DO → so với lần trước → đổi (2 mẫu liên tiếp)
            → publish status "online …"                     thì publish event
 DATA(cmd)  → chép vào queue tĩnh ──────────►  mỗi 10 vòng (1 s): seq++, publish data
 DISCONNECT → cờ connected = false             có cmd trong queue: xử lý, bật/tắt DO, publish ack
```

- Handler của esp-mqtt **không** làm việc nặng, chỉ chép cmd (≤ 160 byte) vào queue tĩnh 4 phần tử; `task_cloud` đợi queue với timeout 100 ms nên cùng một chỗ vừa nhận lệnh vừa giữ nhịp. Đơn giản hơn dùng timer + thư; khi chép `rk` (sau này) thì đổi sang signal `CLOUD_CMD_RX`, `CLOUD_PUBLISH` đúng như bảng mục 6.
- Không có `task_fio` (M2), nên `task_cloud` tạm gọi thẳng `digital_in_is_on()`, `bts5210_get_cmd()`, `bts5210_set()`. Mọi lệnh DO của MQTT đi qua **một hàm** `app_fio_do_set()` để M2 chuyển nguyên hàm đó sang `task_fio` (quy tắc mục 4). Lệnh `do` của console vẫn gọi driver trực tiếp như M0′; `task_cloud` thấy DO đổi thì ghi `event` với `src:"local"`.
- Cấp phát: buffer JSON và queue đều tĩnh. Chỗ động: esp-wifi / esp-mqtt tự cấp phát bên trong IDF (không tránh được); **cJSON chỉ dùng để đọc `cmd`** (hiếm, nhỏ, free ngay), không dùng để đóng gói `data` (đúng điều mục 4 dặn). `data` / `event` / `ack` đóng gói bằng `snprintf` vào buffer tĩnh.
- Chưa kết nối thì không publish và không đệm. `seq` vẫn tăng mỗi giây nên dashboard thấy khoảng trống ở `seq` = số mẫu mất (khớp dặn dò mục 6 `DASHBOARD_SETUP.md`).

## 4. Console và NVS (không nằm trong code hay git)

| Lệnh | Việc |
|---|---|
| `wifi set <ssid> <mật khẩu>` | Lưu NVS (dùng dấu `"` nếu có khoảng trắng). Hiệu lực sau `reboot` (ARCHITECTURE 7.6) |
| `wifi` | Trạng thái: đã kết nối?, SSID, IP, RSSI. **Không in mật khẩu** (chỉ in `***`) |
| `mqtt set <uri>` | Ví dụ `mqtt://192.168.1.20:1883`. Lưu NVS |
| `mqtt` | `mqtt_uri`, `dev_id`, đã kết nối broker chưa, số bản tin đã gửi / nhận |
| `mqtt id <dev_id>` | Đổi mã thiết bị (mặc định `dev01`, khớp dashboard) |

Lưu ý: mật khẩu Wi-Fi nằm dạng chữ thường trong NVS (không mã hóa flash; ngoài phạm vi). Gõ lệnh trên terminal thì mật khẩu hiện trên màn hình và nằm trong lịch sử gõ lệnh (chỉ trong RAM, mất khi reboot). `esp_wifi` sẽ đặt `WIFI_STORAGE_RAM` để IDF không chép thêm một bản mật khẩu vào NVS.

## 5. Định dạng bản tin (khớp `tools/dashboard`; ĐỀ XUẤT, người dùng chưa chốt)

Topic gốc `fioc/<dev_id>/`.

**`data`** (QoS 0, mỗi 1 s), đúng dạng `fn_split` đọc: mỗi điểm `{v, st, seq, t, tv}`, 6 điểm `AI1 AI2 DI1 DI2 DO1 DO2`:

| Điểm | `v` | `st` | Ghi chú trung thực |
|---|---|---|---|
| AI1, AI2 | `null` | `"NOT_READY"` | Chưa có ADS1115 (M1). Không bịa số. Dashboard bỏ qua `v` không phải số, hiện chip "Chưa sẵn sàng" |
| DI1, DI2 | 0 / 1 (1 = ON) | `"OK"` | Đọc chân GPIO7 / GPIO15 qua `digital_in_is_on()` |
| DO1, DO2 | 0 / 1 | `"OK"` hoặc `"OVERLOAD"` | `v` = mức đọc lại tại chân IN (`bts5210_get_cmd`). `OVERLOAD` khi IN = 1 mà ST = 0. **Không báo `OPEN_LOAD`** (v2 chưa có điện trở kéo lên, `PINMAP_V2.md` câu 3) |
| `seq` | tăng 1 mỗi giây, riêng từng điểm cùng giá trị | | Bộ đếm lấy mẫu của `task_cloud`, không phải số lần phần cứng cập nhật |
| `t` | `esp_timer_get_time()/1000` (ms từ lúc boot) | | |
| `tv` | `false` | | Chưa có SNTP nên chưa có giờ thật (D-FW08). Dashboard hiện không dùng `t` / `tv` |

**`status`** (QoS 1, retained): chữ `online fw=<phiên bản> ip=<ip> rssi=<dBm>` gửi một lần mỗi lần (kết nối lại) MQTT; LWT = chữ `offline` (retained, QoS 1). Dùng chữ vì `fn_device` của dashboard coi bản tin bắt đầu bằng `offline` là offline, còn lại là online. Khác `ARCHITECTURE.md` mục 7.5 ở chỗ **không có `uptime`**, vì bản retained không tự cập nhật, uptime sẽ sai sau vài giây. Sẽ ghi lại vào mục 7.5 nếu bạn đồng ý.

**`event`** (QoS 1): một JSON gọn, ví dụ `{"type":"di","ch":1,"on":true,"t":123456,"tv":false}` và `{"type":"do","ch":2,"on":true,"src":"mqtt","t":…,"tv":false}`. `src` là `mqtt` (do `cmd`) hoặc `local` (đổi bằng console). Dashboard hiện nguyên chuỗi. Chưa có chống dội thật (M2, `libraries/debounce`): tạm yêu cầu 2 mẫu 100 ms liên tiếp giống nhau, nên xung DI ngắn hơn ~200 ms bị bỏ.

**`cmd`** (vào, QoS 1) `{"id":"…","op":"do_set","ch":1,"on":true}` → **`ack`** (QoS 1) `{"id":"…","result":"ok|rejected|error","reason":"…"}`:

| Tình huống | `result` | `reason` |
|---|---|---|
| `do_set` hợp lệ, đã đặt chân và đọc lại đúng | `ok` | (bỏ trống) |
| `ch` ngoài 1..2, hoặc thiếu `on` | `rejected` | `bad ch` / `bad on` |
| `op` khác `do_set` (kể cả `do_reset`, `get_status`) | `rejected` | `unsupported op` |
| JSON hỏng / quá dài; `id` có ký tự ngoài `A-Za-z0-9_-` hoặc dài hơn 32 | `error` | `bad json` / `bad id` (ack với `id` rỗng) |
| đọc lại IN khác lệnh | `error` | `readback` |

`ok` chỉ có nghĩa "chân IN đã đặt đúng"; lỗi quá tải xuất hiện ở `st` của `data` và ở `event`, không ở `ack`. `cmd` giao lại hai lần (QoS 1) vẫn đúng vì `do_set` là lệnh đặt trạng thái.

## 6. Kiểm thử và mức "đã kiểm chứng"

1. **Build OK** (`tools/idf.ps1 build`): làm được ngay, không cần board.
2. Không có host test cho firmware, nên logic JSON chỉ kiểm được trên board (bước 3).
3. **Chạy trên DevKit** (cần bạn cắm USB, cho biết cổng COM): `wifi set`, `mqtt set`, `reboot`; xem `mosquitto_sub -t "fioc/#" -v`; dùng chân DI nối dây tay tới GND để đổi DI; gạt công tắc DO trên dashboard hoặc `mosquitto_pub` một `cmd`; kiểm `ack`, `event`, LWT bằng cách rút USB. Chỉ sau đó mới ghi "đã nạp và thấy dữ liệu thật trên dashboard" vào README / `ARCHITECTURE.md`.
4. **Chưa kiểm trên board v2**: DI qua PC817, DO qua BTS5210G, ST thật đều chưa có; trên DevKit trần DO chỉ là mức chân GPIO8 / GPIO17 (đo bằng đồng hồ hoặc LED + điện trở).

## 7. Điều kiện môi trường (cần bạn làm / cho phép)

- Mosquitto bản LAN: dịch vụ Windows `mosquitto` đang giữ cổng 1883 và chỉ nghe localhost. Phải `Stop-Service mosquitto` (PowerShell admin) rồi chạy `mosquitto.exe -c "$env:USERPROFILE\mosquitto\fioc.conf" -v` (`DASHBOARD_SETUP.md` mục 2). Tôi sẽ không tự dừng dịch vụ.
- Wi-Fi laptop loại Public; installer đã có rule tường lửa cho profile Public. Nếu DevKit không vào được broker thì kiểm rule này trước.
- Wi-Fi trường / ký túc xá có thể chặn thiết bị nói chuyện với nhau (client isolation); nếu vậy dùng hotspot điện thoại hoặc router riêng. ESP32-S3 chỉ bắt 2.4 GHz.
- Tắt tab "FIOC thiết bị giả" trong Node-RED, và xóa `status` retained giả (`mosquitto_pub -t fioc/dev01/status -r -n`) trước khi thử, nếu không dữ liệu thật lẫn dữ liệu giả.

## 8. Rủi ro và việc cần cân nhắc

- **DevKit trần, chân không kéo lên:** `io_init()` (M0′) đặt DI1/DI2/ST1/ST2 là ngõ vào *không* kéo lên bên trong, vì board v2 có điện trở ngoài. Trên DevKit trần các chân này thả nổi, nên `DI` nhảy lung tung và `ST` thả nổi có thể báo `OVERLOAD` giả khi DO bật. Xem câu hỏi 1.
- **Chưa có failsafe / khóa lỗi (M2):** mất MQTT thì DO giữ nguyên trạng thái. Broker đang `allow_anonymous`, nên ai trong cùng mạng cũng đổi được DO. **Không nối tải thật** vào DO cho tới khi có failsafe (D-FW09). Nên thêm mật khẩu broker (`DASHBOARD_SETUP.md` mục 7) trước buổi demo.
- **Đổi mạng cần `reboot`** (đúng 7.6), nên chưa phải xử lý đổi cấu hình lúc đang chạy.
- **Dung lượng / RAM:** Wi-Fi + MQTT thêm khoảng vài trăm KB flash, thoải mái trong 4 MB factory; heap kiểm bằng `info`, stack bằng `tasks` sau khi chạy.
- **Sai lệch kiến trúc có chủ đích (ghi lại sau khi làm):** (a) `app_wifi` là file thường chứ chưa phải `task_net`; (b) `app_fio` (thay task_fio) đọc thẳng driver vì chưa có process image / `task_fio`; (c) `status` không có `uptime`. Cả ba sẽ ghi vào `ARCHITECTURE.md` mục 4 / 7.5 để không lệch giữa tài liệu và code.

## 9. Cần bạn quyết trước khi tôi viết code

1. **Kéo lên bên trong chip cho DI1/DI2/ST1/ST2 (3 dòng trong `io_cfg.c`)?** Có: DevKit trần đọc ổn định (DI = off, ST = OK) và vẫn đúng trên board v2 (điện trở trong ~45 kΩ song song 10 kΩ ngoài, không đáng kể). Không: bạn phải tự nối dây kéo lên / xuống khi thử, nếu không `DI` / `ST` nhảy loạn. *Đề xuất: có.*
2. **`status` dạng chữ, không có `uptime`** (mục 5) có được không? Phương án khác: JSON `{"state":"online",…}` cho bản online, LWT vẫn là chữ `offline`; dashboard vẫn chạy nhưng hai dạng khác nhau. *Đề xuất: chữ.*
3. **Có thêm SNTP luôn** (≈ 20 dòng, cần laptop / mạng ra được Internet) để `t` là giờ thật và `tv = true`? Dashboard hiện không dùng `t`. *Đề xuất: để sau, đúng thứ tự M3.*
4. Cổng COM của DevKit và việc cắm USB để nạp: tôi hỏi lại khi build xong.
