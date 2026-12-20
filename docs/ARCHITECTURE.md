# Thiết kế hệ thống firmware FIOC (ĐA2), theo schematic v2

Trạng thái: **cập nhật 14/12/2026 (ngày mạch v2 về): firmware đủ các khối cho board v2, build OK, CHƯA nạp lên board, chưa kiểm chứng trên phần cứng.** Đã code: AI 4–20 mA qua ADS1115 (NE43, hiệu chuẩn 2 điểm), DI chống dội + đếm, DO có FSM khóa lỗi + failsafe, process image + hàng đợi sự kiện (`task_fio`), Ethernet W5500 + Wi-Fi + chọn đường, SNTP, MQTT (data / event / cmd / ack / LWT), Modbus RTU đọc ES35-SW. Danh sách file: `CODE_MAP.md`; các bước thử trên board: `BRINGUP_V2.md`. **Không dùng `rk` của EPCB** (người dùng chốt 13/12/2026): firmware tự viết trên FreeRTOS thuần, chỉ mượn cách tổ chức của mẫu gateway lite. Lịch sử: bản thiết kế 04/12 (theo schematic v2), D-FW14 sửa 06/12, Wi-Fi + MQTT 08/12, cầu tạm node / gateway 09/12 (`NODE_GATEWAY_PLAN.md`, ngoài brief).

## 1. Nguồn yêu cầu

| Nguồn | Lấy vào firmware |
|---|---|
| `50_HARDWARE/IEG-ESP32S3-DA2/IEG-ESP32S3/Quan Gateway_v2.pdf` (04/12) | Phần cứng thật: DevKit N16R8, W5500 Lite (SPI), module RS485 tự đổi chiều, ADS1115 + 2 vòng 4–20 mA shunt 100 Ω, 2 DI PC817, BTS5210G 2 kênh. Bảng chân và các điểm cần kiểm: `PINMAP_V2.md` |
| `00_CURRENT/ĐA2 – Field I O Controller Platform Brief … ver 3.md` (16/11) | Field I/O mỗi board; một codebase; ngoài phạm vi: Edge AI, OTA, web portal, LTE |
| `00_CURRENT/Đánh giá đề xuất thay đổi phạm vi … USB-C và PoE.md` (17/11), mục A | Controller chạy độc lập: Ethernet + MQTT, Wi-Fi dự phòng, cấu hình được mà không nạp lại firmware, **mỗi mẫu có số thứ tự, thời gian, trạng thái**. LoRa để sang ĐATN |
| Người dùng báo 04/12/2026: GVHD muốn thấy kết nối không dây trước có dây | **Cắm cáp Ethernet thì dùng Ethernet W5500, không cắm cáp thì dùng Wi-Fi** (người dùng chốt lại 06/12; bản 04/12 từng ghi Wi-Fi chính). Chưa ghi vào `00_CURRENT` (D-FW14) |
| `00_CURRENT/DA2_bao_cao_50pct_va_danh_gia_tien_do.md`, phần C–D | Kiến trúc riêng 3 lớp, CLI qua USB, lưu NVS |

Chưa có quyết định nào được GVHD duyệt (`00_CURRENT/DECISION_LOG.md`).

## 2. Chỗ v2 lệch với brief (firmware phải biết)

| Hạng mục brief | v2 có gì | Hệ quả cho firmware |
|---|---|---|
| 2 DO, high-side, giới hạn dòng, **có đo dòng** | BTS5210G: giới hạn dòng và ngắt nhiệt có sẵn, chỉ có chân ST số, **không đo dòng** | Chẩn đoán DO chỉ gồm: quá nhiệt / quá tải (khi ON), hở tải (khi OFF, nếu có điện trở kéo lên, xem `PINMAP_V2.md` câu 3). Không báo được giá trị dòng |
| **1 ngõ ra nguồn cảm biến**, bật / tắt được, đo dòng | Không có | Bỏ khỏi firmware. Không hiện thực được "ngắt rồi cấp lại nguồn cho cảm biến bị treo" (ứng viên đào sâu "Chẩn đoán Field I/O") |
| AI: EXC+ theo kênh, giới hạn dòng từng kênh | Nguồn vòng chung từ +VOUT qua D7; mỗi kênh có PTC 50 mA (MICROSMD005F) [INFERRED theo mã linh kiện] | Không tắt được từng kênh. Chẩn đoán AI chỉ dựa trên dòng đo được (NE43) |
| DI cách ly, ON ≈ 8–9 V | PC817 nhưng GND dùng chung với logic; kiểu tiếp điểm kéo về GND, lấy nguồn từ +VOUT | Firmware không đổi; chỉ cần ghi đúng cực tính (0 = ON). Báo cáo phải ghi là không cách ly [INFERRED] |
| Mỗi mẫu có thời gian | Không còn RTC (bản 27/11 có PCF8563) | Giờ thực chỉ có sau khi SNTP đồng bộ. Mẫu mang cờ `time_valid` (D-FW08) |
| Điểm đo cho hướng đào sâu (test point, GPIO đánh dấu thời gian) | Không có test point riêng | Dùng các chân trống trên header DevKit (GPIO39–42) làm chân đánh dấu |

## 3. Phần cứng nhìn từ firmware

```text
                     +--------------------- ESP32-S3 DevKit N16R8 ---------------------+
 Wi-Fi (không cáp) - | radio trong chip, anten ngoài đã lắp trên DevKit                |
 RJ45 -- W5500 ----- | (có cáp)  SPI2 (GPIO matrix) CS4 SCK5 MOSI6 MISO10, INT2, RST9  |
 RS485 - module ---- | UART1 TX13 RX14 (module tự đổi chiều, không có DE)               |
 4-20mA x2 - ADS1115 | I2C0 SDA11 SCL12 @0x48, RDY -> GPIO21 (ngắt, mức thấp)          |
 DI x2 (PC817) ----- | GPIO7, GPIO15 (0 = ON)                                          |
 DO x2 (BTS5210G) -- | IN: GPIO8, GPIO17 (1 = ON); ST: GPIO18, GPIO16 (0 = lỗi)        |
 USB (CH343) ------- | UART0: console REPL     | native USB: log phụ                   |
 LED RGB DevKit ---- | GPIO38 hoặc 48 (RMT)    | nút BOOT: GPIO0 (chỉ đọc sau khi boot)|
                     +-----------------------------------------------------------------+
```

| Khối | Ngoại vi ESP32-S3 | Driver | Nguồn driver |
|---|---|---|---|
| Wi-Fi STA (dùng khi không cắm cáp) | radio trong chip | `esp_wifi` + `esp_netif` | ESP-IDF |
| Ethernet (ưu tiên khi cắm cáp) | SPI2_HOST, ngắt GPIO2 | `esp_eth` W5500 (`esp_eth_mac_new_w5500`) + `esp_netif` | Có sẵn trong ESP-IDF 5.5.3 (`components/esp_eth/src/spi/w5500/`) [VERIFIED trên máy] |
| RS485 / Modbus RTU | UART1 | `espressif/esp-modbus` (master) | Component manager, cần mạng lúc build lần đầu. Ví dụ IDF dùng `^1.0` [VERIFIED trên máy] |
| AI | I2C0 (driver mới `i2c_master.h`), GPIO21 ISR | `drv_ads1115`, tự viết | Datasheet TI SBAS444 |
| DI / DO | GPIO | `bsp` | |
| Thời gian | | `esp_sntp` | ESP-IDF |
| MQTT | | `mqtt` (esp-mqtt) | ESP-IDF |
| LED RGB | RMT | `espressif/led_strip` | Component manager [RECOMMENDATION, không bắt buộc] |

## 4. Tổ chức thư mục và lớp (theo mẫu gateway lite của mentor)

Mentor EPCB (anh Nhã) góp ý ngày 04/12/2026 cho dự án thực tập (`INTERN AT EPCB/music-scheduler-son/anh_Nha_gop_y.txt`, khoảng phút 52–62). Mẫu tham chiếu là `iec-esp32-s3-lite` v1.2.1. Chỉ mượn **cách tổ chức**, không chép code (kể cả `rk`, người dùng chốt 13/12/2026):

1. Chia theo **tầng**, không chia theo tính năng hay theo người làm:
   - `drivers/` chỉ lái phần cứng;
   - `app/` chỉ chứa logic nghiệp vụ, không biết đang dùng chip gì;
   - đổi phần cứng thì chỉ sửa driver.
2. Một file `task_list` để nhìn là biết hệ thống có bao nhiêu task và mỗi task làm gì.
3. Ít task; dùng state machine và hàng đợi thay cho mỗi việc một task.
4. Cấp phát tĩnh (stack, TCB, queue, mutex, buffer). Chỗ cấp phát động còn lại: driver của IDF (Wi-Fi, lwIP, esp-mqtt, UART), cJSON khi nhận `cmd`.
5. Format và comment theo một chuẩn chung.

```text
fioc-esp32s3/main/
  sys/          io_cfg (bảng chân v2, IO an toàn, bus I2C/SPI, dịch vụ ISR), sys_cfg (NVS, reset, heap, uptime)
  drivers/      digital_in/  bts5210/  ads1115/  ethernet/ (W5500)  rs485/  led_rgb/
  libraries/    loop_4_20/ (mA, hiệu chuẩn, NE43, lọc)  do_fsm/ (FSM DO)  debounce/  modbus_rtu/   <- thuần C, có test PC
  app/          task_list + 5 task (task_* mỏng), app_* (logic), shell_* (lệnh console)
```

Quy tắc gọi:
- `app/` gọi `drivers/`, `libraries/`, `sys/`.
- `drivers/` chỉ gọi ESP-IDF và `sys/io_cfg.h`.
- `libraries/` không include header nào của ESP-IDF; test bằng gcc trên PC (`test/`).
- Mọi lệnh điều khiển DO (MQTT, console, failsafe) đi qua **một hàm** `app_fio_do_command()`, để khóa lỗi và nguồn lệnh được xử lý ở cùng một chỗ.

Quy ước code (theo mẫu):
- Mỗi file mở đầu bằng khối `@author / @date / @brief`; các phần trong file ngăn bằng banner `/****…*/`.
- Header khai báo `extern`. Tên hàm và biến `snake_case`, hàm công khai có tiền tố tên file.
- Mỗi file ≲ 200 dòng; vượt thì tách (vd `app_fio.c` / `app_fio_ai.c` / `app_fio_json.c`).
- **Không chép** hai lỗi của mẫu: ghi cứng chân trong file task (mẫu `task_modbus.cpp`); cJSON trên heap cho dữ liệu chu kỳ.

Danh sách từng file, đường đi dữ liệu và cách thêm tính năng: `CODE_MAP.md`.

## 5. Mô hình dữ liệu

Mỗi điểm đo (point) trong process image có:

| Trường | Kiểu | Ý nghĩa |
|---|---|---|
| `id` | enum | `AI1`, `AI2`, `DI1`, `DI2`, `DO1`, `DO2`, `MB_<n>` |
| `value` | float / bool | mA, trạng thái DI, lệnh DO, giá trị Modbus đã quy đổi |
| `status` | `fio_status_t` | OK, NOT_READY, UNDER_RANGE, OVER_RANGE, OPEN_WIRE, SHORT, OVERLOAD (DO), OPEN_LOAD (DO), COMM_ERROR, STALE |
| `seq` | uint32 | Tăng mỗi lần cập nhật điểm |
| `t_mono_us` | int64 | `esp_timer_get_time()` |
| `t_unix_ms` | int64 | Chỉ có nghĩa khi `time_valid` |
| `time_valid` | bool | SNTP đã đồng bộ ít nhất một lần từ lúc boot |

Process image là một mảng tĩnh. Bên ghi (task `fio`, task `mb`) cập nhật dưới mutex. Bên đọc (MQTT, CLI) lấy bản sao nguyên khối, nên không bao giờ đọc phải nửa cũ nửa mới. Sự kiện (lỗi xuất hiện hoặc hết lỗi, DI đổi trạng thái, DO đổi lệnh) đi vào một queue riêng để không bị gộp mất.

## 6. Task và ngân sách thời gian

Năm task, khai báo trong `main/app/task_list.c` (FreeRTOS thuần, stack và TCB tĩnh). Ưu tiên theo D-FW12: Field I/O > node / Modbus > mạng > console. Task của IDF (Wi-Fi, lwIP, esp-mqtt, event loop) chạy ở ưu tiên riêng của IDF.

| Task | Ưu tiên | Nhịp | Việc | Ngân sách |
|---|---|---|---|---|
| `task_fio` | 6 | 10 ms (`vTaskDelayUntil`) | `app_fio_io_scan()`: DI chống dội (mặc định 3 mẫu = 30 ms) + đếm, đọc ST, FSM DO, failsafe; `app_fio_ai_step()`: một bước đọc ADS1115 không chặn | Đo được bằng lệnh `fio` (chu kỳ lớn nhất, xử lý lâu nhất, số lần trễ nhịp) |
| `task_life` | 5 | 500 ms | Nuôi watchdog, LED RGB báo trạng thái | |
| `task_node` | 4 | 2 s | Đọc ES35-SW qua Modbus (vai trò standalone / node) | Tối đa 500 ms mỗi lần hỏi |
| `task_cloud` | 3 | 100 ms + queue | Chọn đường mạng, SNTP, MQTT: gửi `data` mỗi 1 s, gửi `event` từ hàng đợi của `fio`, xử lý `cmd` | |
| `task_console` | 2 | sự kiện | REPL trên UART0 | |

- **AI không chặn:** mỗi nhịp 10 ms đọc kết quả kênh hiện tại (chân RDY đã xuống, hoặc bit OS báo xong sau 2 nhịp) rồi bắt đầu chuyển đổi kênh kia. Ở 128 SPS một lần chuyển đổi ~7,8 ms nên mỗi kênh có mẫu mới mỗi 20 ms; trung bình trượt 4 mẫu (80 ms). Không task nào phải chờ ADS1115.
- **Watchdog:** `task_fio` và `task_life` đăng ký TWDT (5 s, panic = reset). Khi boot lại, DO luôn OFF (mục 8).
- **Dữ liệu:** `task_fio` ghi process image dưới một mutex; `task_cloud` và console lấy bản sao nguyên khối. Sự kiện đi qua một queue tĩnh 16 phần tử; queue đầy thì đếm `ev_dropped`.

## 7. Thiết kế từng khối

### 7.1 AI 4–20 mA (ADS1115)

- **Cấu hình** theo datasheet TI:
  - single-shot (MODE = 1);
  - MUX = AIN0–AIN1 cho kênh 1, AIN2–AIN3 cho kênh 2;
  - PGA ±4.096 V: LSB 125 µV, tương ứng 1.25 µA trên shunt 100 Ω;
  - DR = 128 SPS;
  - COMP_QUE ≠ 11, Hi_thresh MSB = 1, Lo_thresh MSB = 0, để chân ALERT/RDY báo conversion-ready (ở single-shot, chân xuống thấp khi chuyển đổi xong).
- **Vì sao chọn ±4.096 V:** dải ±2.048 V chỉ chứa được tới 20.48 mA. NE43 cần thấy được dòng > 21 mA để báo lỗi, nên phải dùng dải ±4.096 V. Với 100 Ω, 24 mA ứng với 2.4 V, vẫn nhỏ hơn VDD + 0.3 V.
- **Chờ RDY:** ngắt sườn xuống trên GPIO21 báo cho task qua task notification, timeout 20 ms. Hết thời gian mà chưa có RDY thì đọc thanh ghi Config, bit OS. Vẫn hỏng thì đánh dấu `COMM_ERROR` và đếm lỗi.
- **Quy đổi:** I(mA) = V / 100 Ω × 1000, rồi áp hiệu chuẩn 2 điểm (4 mA và 20 mA) lưu trong NVS. Mặc định gain 1, offset 0.
- **Trạng thái theo NAMUR NE43** [RECOMMENDATION, ngưỡng cấu hình được]:

  | Dòng đo | Trạng thái |
  |---|---|
  | < 3.6 mA | OPEN_WIRE |
  | 3.6–3.8 mA | UNDER_RANGE |
  | 3.8–20.5 mA | OK |
  | 20.5–21 mA | OVER_RANGE |
  | > 21 mA | SHORT |

  Ngưỡng được áp có trễ (hysteresis) để trạng thái không nhảy qua lại.
- **Lọc:** trung bình trượt N mẫu (mặc định 4). Có thể lấy 2 mẫu cách nhau 10 ms rồi lấy trung bình để triệt nhiễu 50 Hz, vì 10 ms là nửa chu kỳ 50 Hz [INFERRED, kiểm bằng đo].

### 7.2 DI

- Lấy mẫu 5 ms trong `fio_io`. Chống dội: trạng thái chỉ đổi khi N mẫu liên tiếp giống nhau (mặc định N = 4, tức 20 ms).
- Mỗi kênh có bộ đếm sườn lên, lưu trong RAM (chưa lưu NVS) và thời điểm đổi trạng thái gần nhất.
- Muốn đếm xung nhanh hơn khoảng 25 Hz thì chuyển sang PCNT (có bộ lọc glitch) [RECOMMENDATION, chỉ làm khi có nhu cầu].

### 7.3 DO (BTS5210G)

Cách đọc chân ST lấy từ truth table và bảng thời gian trong datasheet BTS5210G Rev 1.3:

| IN | ST | Nghĩa | Đọc tin được sau |
|---|---|---|---|
| 0 | 1 | Tắt, bình thường | |
| 0 | 0 | **Hở tải** (V_OUT > V_OUT(OL) 1.7 / 2.8 / 4.0 V min/typ/max; chỉ có nghĩa nếu OUT được kéo lên Vbb) | ≤ 500 µs sau sườn xuống của IN |
| 1 | 1 | Bật, bình thường (hở tải lúc ON **không** được báo) | ST hết báo hở tải: typ 10, max 20 µs sau sườn lên của IN |
| 1 | 0 | **Quá nhiệt / quá tải** (chập tải → giới hạn dòng → ngắt nhiệt) | Quá tải: **≥ 30 µs** sau sườn lên của IN (datasheet chỉ cho giá trị nhỏ nhất, không có lớn nhất) |

Cột thời gian lấy từ bảng "Input and Status Feedback" (td(STon), td(SToff)) của datasheet Rev 1.3 [VERIFIED 10/12/2026]. Bản trước của bảng này ghi quá nhiệt/quá tải "≤ 20 µs" là đọc nhầm: 20 µs (max) là thời gian ST trả về sau **sườn xuống** của IN khi đang quá nhiệt. Hệ quả:
- Không có giới hạn trên cho thời gian báo quá tải, nên thời gian phát hiện lỗi DO phải **đo** (T-DO-1), không suy ra từ datasheet.
- Lệnh console `do <ch> on` hiện chờ 2 ms rồi đọc ST một lần (`shell_io.c`): đủ cho hở tải (≤ 500 µs) nhưng **không bảo đảm** bắt được quá tải. FSM dùng ≥ 2 mẫu liên tiếp nên không bị ảnh hưởng.

FSM mỗi kênh:

```text
          cmd ON                    ST=0 trong >= 2 mẫu (10 ms)
  OFF ------------> ON ----------------------------------------> FAULT (latched)
   ^  <------------  |                                             | IN bị kéo về 0
   |     cmd OFF     |                                             |
   +--------------------------------- cmd RESET (CLI/MQTT) <-------+
  OFF: nếu cấu hình open_load_detect=1 và ST=0 kéo dài -> cảnh báo OPEN_LOAD (không khóa)
```

- **FAULT tự khóa:** firmware kéo IN = 0 và chỉ cho bật lại sau lệnh RESET. Chip tự bật lại khi đã nguội (datasheet Figure 3b), nhưng firmware không để nó tự lặp vòng bật / ngắt [RECOMMENDATION, D-FW09].
- **Failsafe khi mất nguồn lệnh:** mỗi DO có cấu hình `failsafe = OFF | HOLD`, mặc định OFF. Áp dụng khi kênh được lệnh qua MQTT mà mất MQTT quá `failsafe_s` giây (mặc định 30 s).
- **Khởi động:** DO luôn OFF và không khôi phục trạng thái trước khi reset.
- **Phát hiện hở tải** mặc định tắt (`open_load_detect = 0`) cho tới khi phần cứng có điện trở kéo lên (`PINMAP_V2.md` câu 3).

### 7.4 RS485 / Modbus RTU master

- Dùng `esp-modbus` ở chế độ master, UART1 chạy chế độ UART thường (không dùng RS485 half-duplex của driver UART, vì module tự đổi chiều).
- **Bảng poll** trong NVS, tối đa 16 dòng. Mỗi dòng gồm: slave id, function (03/04), địa chỉ, số thanh ghi, chu kỳ, kiểu dữ liệu, hệ số, tên điểm.
- **Thống kê theo slave:** số lần OK, timeout, lỗi CRC, exception, và độ trễ phản hồi gần nhất. Kết quả ghi vào process image (`MB_<n>`); lỗi liên tiếp quá ngưỡng thì điểm chuyển sang `COMM_ERROR`.
- **Rủi ro:** module tự đổi chiều dựa vào đường TX, nên thời gian chuyển về chế độ nhận phụ thuộc mạch RC trên module [UNKNOWN]. Đo bằng máy phân tích logic ở M4, thử ở 9600 và 115200 baud.

### 7.5 Mạng và MQTT

- **Wi-Fi STA là đường dùng khi không cắm cáp Ethernet** (người dùng chốt 06/12; GVHD muốn thấy kết nối không dây, 04/12):
  - SSID / mật khẩu đặt qua console và lưu NVS. Không có web portal hay provisioning qua BLE (ngoài phạm vi).
  - Tự kết nối lại với backoff 1 s → 2 s → … → 30 s.
  - DevKit đã lắp anten ngoài (người dùng báo 04/12). RSSI vẫn được ghi vào `status` và `health` để có số liệu khi demo.
- **Ethernet W5500 là đường ưu tiên khi có cáp:**
  - SPI 20 MHz [ASSUMPTION], ngắt trên GPIO2, reset trên GPIO9;
  - DHCP mặc định, IP tĩnh cấu hình được;
  - MAC lấy từ eFuse (`esp_read_mac(ESP_MAC_ETH)`).
  - Luôn bật sẵn, để khi chuyển đường không phải chờ khởi tạo.
- **Chọn đường:**
  - Hai netif cùng chạy, Wi-Fi giữ kết nối nền cả khi đang dùng Ethernet để rút cáp là chuyển được ngay [RECOMMENDATION]. Đổi lại tốn thêm điện và board có thêm một IP trên mạng.
  - ESP-IDF 5.5.3 mặc định đặt `route_prio` của Wi-Fi STA = 100, Ethernet = 50 (`esp_netif_defaults.h`) [VERIFIED trên máy], tức mặc định Wi-Fi thắng. Muốn Ethernet thắng khi có cáp thì phải đặt `route_prio` của Ethernet cao hơn Wi-Fi (ví dụ 120) lúc tạo netif [RECOMMENDATION, kiểm ở M3].
  - Cắm cáp: link-up, DHCP xong (có IP) thì Ethernet thành default route. Rút cáp: link-down thì `esp_netif` tự chuyển default về Wi-Fi.
  - Chống nhảy qua lại khi cáp lỏng: chỉ chuyển sang Ethernet sau khi Ethernet giữ IP liên tục `eth_back_s` giây (đề xuất 5 s [ASSUMPTION]). Rút cáp thì chuyển ngay, không chờ.
- **Kết nối MQTT khi đổi đường (đã code 14/12, `app_net` + `app_mqtt`):** `app_net_tick()` (gọi từ `task_cloud` mỗi 100 ms) chọn đường, gọi `esp_netif_set_default_netif()` và tăng số thứ tự đường. `app_mqtt_tick()` thấy số thứ tự đổi thì hủy client cũ, tạo client mới bind vào interface của đường mới (D-FW15). Sau khi nối broker, board gửi `event` `{"type":"net","path":"eth|wifi","ip":...,"connects":N}` để đo thời gian chuyển đường.
- **Đo cho buổi demo:** thời gian từ lúc rút cáp Ethernet tới lúc MQTT online lại qua Wi-Fi, và ngược lại khi cắm cáp. Ghi vào `event` kèm tên đường (`wifi` / `eth`).
- **SNTP:** server cấu hình được. Lần đồng bộ đầu tiên thì bật `time_valid`.
- **MQTT** (esp-mqtt), topic gốc `fioc/<device_id>/`:

  | Topic | Hướng | QoS | Nội dung |
  |---|---|---|---|
  | `status` | ra, retained | 1 | `online fw=<phiên bản> ip=<ip> rssi=<dBm>` (chữ, gửi một lần mỗi lần nối broker; **không có uptime** vì bản retained không tự cập nhật); LWT = `offline` [đã code 08/12, chưa nạp board] |
  | `data` | ra | 0 | Process image mỗi chu kỳ: mỗi điểm gồm `v`, `st`, `seq`, `t`, `tv` |
  | `event` | ra | 1 | Lỗi xuất hiện / hết lỗi, DI đổi trạng thái, DO đổi lệnh (kèm nguồn lệnh) |
  | `cmd` | vào | 1 | `{"id":"…","op":"do_set","ch":1,"on":true}`, `do_reset`, `get_status` |
  | `ack` | ra | 1 | `{"id":"…","result":"ok|rejected|error","reason":"…"}` |

- **Đệm khi mất mạng:** chỉ giữ một vòng đệm sự kiện trong RAM (ví dụ 64 sự kiện). Đệm dữ liệu chu kỳ xuống flash là PLANNED, chỉ làm nếu còn thời gian.

### 7.6 Cấu hình (NVS) và CLI

| Namespace | Khóa chính |
|---|---|
| `sys` | `dev_id`, `pub_period_ms`, `log_level` |
| `net` | `wifi_ssid`, `wifi_pass`, `eth_back_s` (thời gian Ethernet phải giữ IP ổn định trước khi chuyển sang, mặc định 5 [ASSUMPTION]), `eth_en`, `eth_dhcp`, `eth_ip/mask/gw`, `sntp_srv`, `mqtt_uri`, `mqtt_user`, `mqtt_pass` |
| `ai` | Mỗi kênh: `cal_gain`, `cal_off`, `filt_n`, ngưỡng NE43, `enabled` |
| `di` | `debounce_n` |
| `do` | Mỗi kênh: `failsafe`, `failsafe_s`, `open_load_detect` |
| `mb` | `baud`, `parity`, bảng poll (blob có số phiên bản) |

- Mỗi blob có `schema_ver`; sai phiên bản thì nạp mặc định và ghi sự kiện.
- Nhóm lệnh CLI dự kiến: `info`, `pins`, `di`, `do`, `ai [raw|cal]`, `mb [poll|stats]`, `net`, `mqtt`, `cfg get|set|save|reset`, `log`, `reboot`.
- Đổi cấu hình mạng cần reboot. Đổi cấu hình Field I/O có hiệu lực ngay.

### 7.7 Chỉ thị và nút

- **LED RGB** của DevKit:
  - xanh lá nháy chậm: chạy bình thường, MQTT đã kết nối;
  - vàng: chưa có mạng hoặc MQTT;
  - đỏ: có điểm lỗi hoặc DO đang khóa lỗi;
  - xanh dương: đang ở chế độ cấu hình.

  GPIO38 hay GPIO48 chưa biết: bring-up thử cả hai bằng lệnh `led test`.
- **Nút BOOT (GPIO0)** sau khi boot: nhấn giữ 10 s để xóa cấu hình về mặc định [RECOMMENDATION, không bắt buộc].

### 7.8 Health và đo đạc

- **Lúc boot:** ghi lý do reset, đếm số lần boot (NVS), đếm số lần TWDT kích hoạt.
- **Mỗi giây:** heap tự do, heap nhỏ nhất từng có, stack high-water của từng task.
- **Chân đánh dấu** (GPIO39–42, mặc định tắt khi build): bật / tắt ở đầu và cuối chu kỳ `fio_ai`, khi gửi / nhận Modbus và khi publish MQTT, để đo jitter bằng máy phân tích logic. Phục vụ ứng viên đào sâu "Lập lịch".

## 8. Trạng thái an toàn và xử lý lỗi

| Tình huống | Hành vi |
|---|---|
| Boot / reset (kể cả do watchdog) | `bsp_init` đặt DO IN = 0 trước mọi việc khác. Trong lúc reset, IN thả nổi và tải kéo xuống bên trong BTS5210G giữ DO tắt [INFERRED] |
| ADS1115 không trả lời | AI = `COMM_ERROR`, thử lại mỗi chu kỳ; DO không bị ảnh hưởng |
| DO quá tải / quá nhiệt | Khóa FAULT, gửi sự kiện, chờ RESET |
| Rút cáp Ethernet | Chuyển sang Wi-Fi, MQTT kết nối lại. Mất cả hai đường thì không có mạng, Field I/O vẫn chạy cục bộ |
| Mất cả hai đường | Field I/O và failsafe DO vẫn chạy; sự kiện giữ trong vòng đệm RAM; LED vàng |
| Mất MQTT quá `failsafe_s` | DO được lệnh qua MQTT về trạng thái failsafe của kênh đó |
| Modbus slave không trả lời | Điểm đó = `COMM_ERROR` sau N lần; vẫn poll tiếp |
| NVS hỏng hoặc sai phiên bản | Nạp mặc định, ghi sự kiện, chạy tiếp |

## 9. Quyết định firmware

| ID | Quyết định | Lý do | Trạng thái |
|---|---|---|---|
| D-FW01 | Project mới `fioc-esp32s3`, không sửa tiếp bản EPCB lite | Bản EPCB thừa so với phạm vi (web UI, FOTA, ThingsBoard) | Self, 28/11 |
| D-FW02 | **Không dùng `rk` của EPCB.** FreeRTOS thuần, `task_list` tự viết, FSM ở `libraries/do_fsm` (bản 04/12 từng cho phép chép rk khi hiểu, `RK_KERNEL.md` chỉ còn là tài liệu đọc hiểu mẫu) | Người dùng chốt 13/12/2026 | Self, 13/12 |
| D-FW03 | Console REPL trên UART0 (CH343), log phụ qua native USB | Cả hai cổng USB nằm trên DevKit | Self, 28/11 |
| D-FW04 | Không OTA: nvs 64 KB + factory 4 MB | OTA ngoài phạm vi | Self, 28/11 |
| D-FW05 | Tick FreeRTOS 1 kHz | Cần độ phân giải 1 ms để đo chu kỳ và jitter | Self, 28/11 |
| D-FW06 | Nguồn gán chân là schematic v2 (PDF 04/12). `PINMAP_V2.md` là bảng kiểm, `board_pins.h` chép theo | Bản 27/11 đã bị thay | **Đề xuất 04/12** |
| D-FW07 | ADS1115 single-shot, PGA ±4.096 V, 128 SPS, vi sai; đọc mức chân RDY mỗi nhịp 10 ms (không dùng ngắt), dự phòng hỏi bit OS | Đủ dải cho NE43 (> 21 mA); không chặn task_fio | Đã code 14/12, chưa chạy trên board |
| D-FW08 | Không RTC: thời gian lấy từ SNTP, mẫu có cờ `time_valid` | v2 bỏ PCF8563 | **Đề xuất 04/12** |
| D-FW09 | Lỗi DO tự khóa, chỉ bật lại bằng lệnh reset (console `do <ch> reset`, MQTT `do_reset`); DO luôn OFF khi boot; failsafe mặc định OFF sau 30 s mất broker | An toàn hơn cho tải thật | Đã code 14/12 (`libraries/do_fsm`, có test PC), chưa chạy trên board |
| D-FW10 | Modbus RTU master tự viết (`libraries/modbus_rtu` + `app_modbus`), không dùng `esp-modbus` | Chỉ cần đọc FC03/04; tự viết thì giải thích được và test được trên PC; không cần mạng lúc build | Self, 09/12 |
| D-FW11 | W5500 dùng `esp_eth` có sẵn trong IDF 5.5.3, chế độ ngắt (GPIO2), SPI 16 MHz, địa chỉ PHY 1 (mặc định ví dụ IDF), MAC lấy từ eFuse | Không cần thêm component | Đã code 14/12, chưa chạy trên board |
| D-FW12 | Ưu tiên task: Field I/O > Modbus > mạng | Vòng đọc tại chỗ không bị lưu lượng mạng làm trễ | **Đề xuất 04/12** |
| D-FW13 | Tổ chức thư mục theo tầng như mẫu gateway lite: `main/app`, `main/drivers`, `main/libraries`, `main/sys`; một `task_list`; 5 task (không có `components/rk`) | Góp ý mentor 04/12 | Self, 04/12; sửa 14/12 |
| D-FW14 | ~~Wi-Fi chính, Ethernet dự phòng, quay về Wi-Fi sau 30 s~~ → **Cắm cáp thì dùng Ethernet W5500, không cắm cáp thì dùng Wi-Fi**; chuyển sang Ethernet sau khi giữ IP 5 s, rút cáp thì chuyển ngay; đổi đường thì MQTT kết nối lại | Người dùng chốt 06/12 (bản 04/12 là Wi-Fi chính, theo ý GVHD muốn thấy không dây). Tài liệu 17/11 ghi Ethernet chính, Wi-Fi dự phòng, nên giờ gần lại với bản đó | Self, sửa 06/12; chưa ghi vào `00_CURRENT` |
| D-FW15 | Chọn đường bằng `esp_netif_set_default_netif()` do firmware tự gọi, **và** bind socket MQTT vào interface của đường đang chọn (`network.if_name` của esp-mqtt); đổi đường thì hủy rồi tạo lại client MQTT | `ip4_route()` của lwIP trong IDF 5.5.3 chọn interface cùng subnet trước default route [VERIFIED đọc mã `components/lwip/lwip/src/core/ipv4/ip4.c`], nên khi Wi-Fi và Ethernet cùng router, chỉ đổi default route thì MQTT không đổi đường | Self, 14/12; chạy trên board B qua Wi-Fi từ 19/12 (sau khi sửa lỗi cỡ buffer `ifr_name`, `BRINGUP_V2.md` mục "Kết quả"); chưa thử đổi đường Ethernet |

## 10. Lộ trình

Mỗi mốc có điều kiện xong rõ ràng. "Build OK", "chạy trên DevKit" và "đã kiểm trên board v2" là ba mức khác nhau.

| Mốc | Nội dung | Thử trên | Xong khi |
|---|---|---|---|
| M0′ | Chuyển cây thư mục sang mục 4; `sys/io_cfg.h` theo v2; driver DI, BTS5210 (IN/ST), khởi tạo bus I2C/SPI/UART; console `pins`, `di`, `st`, `i2cscan`, `led` | DevKit trần | Nạp được; CLI chạy; xác định được LED RGB ở 38 hay 48 |
| M1 | `drivers/ads1115` + AI ra mA; lệnh `ai` (code xong 14/12) | DevKit + ADS1115 trên breadboard + điện trở 100 Ω + nguồn dòng | Sai lệch so với đồng hồ đo ghi được thành bảng (4, 12, 20 mA) |
| M2 | `task_fio` + `app_fio`: process image, NE43, hiệu chuẩn 2 điểm trong NVS, DI chống dội + đếm, FSM DO, failsafe (code xong 14/12) | DevKit (giả lập ST bằng dây nối GND), sau đó board v2 | Mọi trạng thái của FSM và NE43 được kích ra được bằng tay |
| M3 | Mạng: W5500 khi cắm cáp, Wi-Fi khi không cắm cáp, SNTP, MQTT (data / event / cmd / ack / LWT) (code xong 14/12) | DevKit + module W5500 + broker trên PC | Rút cáp thì chuyển sang Wi-Fi, cắm lại thì về Ethernet sau 5 s ổn định; đo được thời gian chuyển; lệnh DO qua MQTT có ack |
| M4 | Modbus RTU master (đã có: đọc ES35-SW, `mb read`); bảng poll nhiều slave: chưa làm | DevKit + module RS485 + slave giả lập trên PC (USB-RS485) | Poll ổn định 1 giờ, đếm lỗi đúng khi rút dây |
| M5 | Tích hợp trên board v2: bring-up nguồn, trạng thái an toàn, thử lỗi (chập DO, hở vòng AI, rút LAN) | Board v2 | Danh sách kiểm M5 đạt hết, có log |
| M6 | Đo đạc cho hướng đào sâu (chân đánh dấu, jitter, thống kê) | Board v2 | Có số đo |

M0′ đến M4 làm được trên DevKit trong lúc chờ board.

## 11. Việc còn mở

**Chờ người vẽ mạch** (chi tiết ở `PINMAP_V2.md` mục 5):

1. Cấp nguồn DevKit từ hai đường (chân 3V3 và USB).
2. +VOUT lấy từ đâu, 12 V hay 24 V.
3. Điện trở kéo lên ở OUT để phát hiện hở tải.
4. Có cần LED trên vỏ hộp không.
5. J1 SMA để làm gì.

**Firmware:**

- [UNKNOWN] Thời gian module RS485 tự đổi về chế độ nhận. Đo ở M4.
- [UNKNOWN] Module W5500 Lite có điện trở kéo lên ở INT / RST không. Firmware vẫn bật pull-up trong chip.
- [ASSUMPTION] SPI 20 MHz qua GPIO matrix. Thử tăng ở M3.
- [UNKNOWN] Nguồn 12 V hay 24 V: quyết định ngưỡng DI và tải tối đa cho transmitter 2 dây. Firmware không đo được.
- Ứng viên đào sâu "Chẩn đoán Field I/O" bị thu hẹp vì không có nguồn cảm biến bật / tắt được và DO không đo dòng (mục 2). Cần cân nhắc khi chọn hướng.
