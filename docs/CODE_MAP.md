# Bản đồ code (đọc file này trước khi đọc code)

Cập nhật 14/12/2026. File này trả lời ba câu: **file nào làm gì**, **dữ liệu đi đường nào**, **muốn thêm thứ gì thì sửa chỗ nào**. Nó mô tả code *hiện có*; lý do thiết kế nằm ở `ARCHITECTURE.md`, các bước thử trên board ở `BRINGUP_V2.md`.

**Trạng thái:**
- Build OK (14/12, 0 warning, app 0x10c670 B ≈ 1,05 MB, phân vùng 4 MB còn trống 74 %).
- Bốn thư viện `libraries/` đã chạy test trên PC (`test/`).
- **Chưa nạp lên board v2, chưa kiểm chứng trên phần cứng.**

## 1. Quy tắc chia tầng

```
main/
  sys/        gán chân + chức năng hệ thống (reset, heap, uptime, NVS init)
  drivers/    mỗi IC một thư mục, CHỈ nói chuyện với phần cứng
  libraries/  logic thuần C, KHÔNG include ESP-IDF, test được trên PC
  app/        logic ứng dụng; task_* mỏng, app_* chứa việc cụ thể, shell_* là lệnh console
```

- **Quy tắc gọi** (một chiều, từ trên xuống): `app` → `drivers` / `libraries` / `sys`. `drivers` chỉ gọi ESP-IDF và `sys/io_cfg.h`. `libraries` không gọi ai.
- **Đặt tên:**
  - `task_x` là một task FreeRTOS: vòng lặp mỏng, chỉ điều phối.
  - `app_x` là module logic do task gọi, không tự có vòng lặp.
  - `shell_x` là một nhóm lệnh console.
  - Hàm công khai luôn có tiền tố tên file.
- **Kích thước:** mỗi file ≲ 200 dòng. File nào vượt thì tách.
  - Hai file đang vượt (14/12): `app_fio.c` (≈ 300 dòng) và `app_fio_ai.c` (≈ 250 dòng).
  - Muốn tách tiếp thì phải chia sẻ trạng thái tĩnh qua header nội bộ, nên tạm để nguyên.
- **Không dùng `rk` của EPCB** (người dùng chốt 13/12/2026): FreeRTOS thuần, bảng task tự viết.

## 2. Từng file làm gì

### sys/
| File | Việc |
|---|---|
| `io_cfg.h/.c` | **Nơi duy nhất khai báo chân** (bảng chân v2 + `IO_PIN_LIST`). `io_init()` đưa DO về OFF trước tiên, giữ W5500 ở reset, khởi tạo bus I2C và SPI, cài dịch vụ ISR GPIO (W5500 cần) |
| `sys_cfg.h/.c` | reset có hẹn, lý do reset, heap, `sys_uptime_ms()`, `sys_nvs_init()` |

### drivers/
| Thư mục | Việc |
|---|---|
| `digital_in/` | đọc DI (PC817, mức 0 = ON) |
| `bts5210/` | đặt IN, đọc ST của DO (BTS5210G), giải nghĩa ST theo truth table |
| `ads1115/` | ADS1115 qua I2C 400 kHz: bắt đầu chuyển đổi single-shot, đọc mức chân RDY, hỏi bit OS, đọc kết quả |
| `ethernet/` | `eth_w5500_init()`: cài driver `esp_eth` cho W5500 (SPI 16 MHz, INT GPIO2, RST GPIO9, MAC từ eFuse) |
| `rs485/` | UART1 cho module TTL-RS485 tự đổi chiều: gửi, nhận, `rs485_flush_rx()` |
| `led_rgb/` | LED RGB của DevKit (RMT); chân chưa dò (`LED_RGB_IO_PIN = GPIO_NUM_NC`) |

### libraries/ (không phụ thuộc phần cứng)
| Thư mục | Việc | Test PC |
|---|---|---|
| `loop_4_20/` | số đo ADC → mA, hiệu chuẩn 2 điểm, trung bình trượt, trạng thái NAMUR NE43 có trễ | đạt (`test_loop_4_20.c`) |
| `do_fsm/` | FSM một kênh DO: OFF / ON / FAULT tự khóa, cờ hở tải | đạt (`test_do_fsm.c`) |
| `debounce/` | chống dội: giá trị chỉ đổi sau N lần đọc liên tiếp giống nhau | đạt |
| `modbus_rtu/` | CRC16, dựng yêu cầu FC03/04, kiểm phản hồi | đạt |

### app/: khởi động và task
| File | Việc |
|---|---|
| `app.c` | `app_main`: io → rs485 → nvs → `app_fio_init` → `app_net_init` (W5500 + Wi-Fi) → modbus → espnow → tạo task |
| `task_list.c/.h` | **Bảng mọi task** (id, handler, ưu tiên, stack tĩnh). Muốn biết hệ thống có task nào thì chỉ đọc file này |
| `task_fio.c` | nhịp 10 ms: `app_fio_io_scan()` + `app_fio_ai_step()`; đo chu kỳ / jitter; đăng ký watchdog |
| `task_life.c` | nhịp 500 ms: nuôi watchdog, LED RGB báo trạng thái |
| `task_console.c` | REPL trên UART0 |
| `task_cloud.c` | một queue + nhịp 100 ms: chọn đường mạng, SNTP, nhận `cmd` từ MQTT và gói từ node, mỗi 1 s đẩy `data`, đẩy `event` từ hàng đợi của `fio` |
| `task_node.c` | mỗi 2 s hỏi ES35-SW qua Modbus (vai trò standalone / node); vai trò gateway thì tự xóa |

### app/: module logic
| File | Việc |
|---|---|
| `app_fio.c/.h` | **Process image** (AI, DI, DO) dưới một mutex, hàng đợi sự kiện, DI chống dội + đếm, FSM DO, failsafe, `app_fio_do_command()` (chỗ duy nhất đổi DO) |
| `app_fio_ai.c/.h` | vòng đọc ADS1115 không chặn (mỗi nhịp một bước), lọc, NE43, hiệu chuẩn 2 điểm lưu NVS |
| `app_fio_json.c` | tên trạng thái / điểm, đóng gói JSON `data` / `event` (thời gian thật nếu đã có SNTP) |
| `app_net.c/.h` | khởi tạo netif, Ethernet W5500, chọn đường (Ethernet khi cắm cáp và giữ IP `eth_back_s` giây, không thì Wi-Fi) |
| `app_wifi.c/.h` | Wi-Fi STA, tự nối lại backoff 1→30 s, IP / RSSI |
| `app_time.c/.h` | SNTP (khởi động khi có mạng lần đầu), đổi ms từ lúc boot ra ms UTC |
| `app_mqtt.c/.h` | nối broker qua **đúng interface của đường đang chọn**, LWT, status, subscribe `cmd`, publish; đổi đường thì tạo lại client |
| `app_cmd.c/.h` | xử lý `cmd` (`do_set`, `do_reset`), gọi `app_fio_do_command`, trả `ack` |
| `app_cfg.c/.h` | đọc / ghi chuỗi trong NVS, tên namespace và khóa, vai trò |
| `app_node.c/.h` | phía gateway: nhận gói node, đẩy `fioc/<node_id>/{data,status,event}`, STALE sau 10 s |
| `app_espnow.c/.h` | ESP-NOW: gửi / nhận `node_packet_t`, lọc MAC, thống kê |
| `app_modbus.c/.h` | Modbus master trên `rs485` (có mutex), dùng `libraries/modbus_rtu` |

### app/: lệnh console
| File | Lệnh |
|---|---|
| `shell.c/.h` | `info`, `pins`, `tasks`, `reboot`; đăng ký các nhóm; `shell_save_cfg()` dùng chung |
| `shell_io.c` | đọc thô phần cứng (bring-up): `di`, `st`, `i2cscan`, `led`, `rs485` |
| `shell_fio.c` | `do` (qua FSM), `ai` (đọc, hiệu chuẩn), `fio` (image, cấu hình, đo chu kỳ) |
| `shell_net.c` | `net`, `wifi`, `mqtt`, `espnow` |
| `shell_node.c` | `role`, `node`, `mb` |

## 3. Dữ liệu đi đường nào

```
Field I/O của board:
  task_fio (10 ms) --app_fio_io_scan / app_fio_ai_step--> process image (mutex) + hàng đợi sự kiện
  task_cloud (1 s)  --app_fio_get_image--> app_fio_pack_data --> app_mqtt (data, QoS 0)
  task_cloud (100 ms) --app_fio_event_get--> app_fio_pack_event --> app_mqtt (event, QoS 1)

Lệnh DO:
  broker --> app_mqtt (callback, task esp-mqtt) --> queue của task_cloud --> app_cmd --> app_fio_do_command --> do_fsm + bts5210 ; ack --> app_mqtt
  console `do` --> app_fio_do_command (cùng một hàm)
  failsafe: task_fio thấy lệnh cuối từ MQTT mà quá do_fs_s giây không thấy app_fio_link_alive() --> tắt

Mạng:
  app_net_tick (100 ms, task_cloud) chọn đường --> esp_netif_set_default_netif ; app_mqtt_tick thấy đổi đường --> tạo lại client bind interface mới

Cảm biến ES35-SW (vai trò standalone):
  task_node --app_modbus--> rs485 --> ES35-SW ; task_node --task_cloud_post_packet--> queue --> app_node --> app_mqtt
Vai trò node / gateway (cầu tạm 2 DevKit, ngoài brief): NODE_GATEWAY_PLAN.md
```

## 4. Muốn làm X thì sửa ở đâu

| Việc | Sửa |
|---|---|
| Đổi chân GPIO | `sys/io_cfg.h` (rồi `docs/PINMAP_V2.md`) |
| Thêm lệnh console | thêm hàm `cmd_*` + một dòng trong bảng `s_cmds[]` của file `shell_*.c` đúng nhóm |
| Thêm task | một dòng trong bảng `task_list.c` + id trong `task_list.h` (cùng thứ tự); tạo `task_xxx.c/.h` |
| Thêm khóa NVS | tên khóa trong `app_cfg.h`, đọc bằng `app_cfg_get_str` |
| Đổi ngưỡng NE43 / bộ lọc AI | `libraries/loop_4_20` (chạy lại `test/test_loop_4_20.c`) |
| Đổi luật khóa lỗi DO | `libraries/do_fsm` (chạy lại `test/test_do_fsm.c`) |
| Đổi dạng JSON `data` / `event` | `app_fio_json.c` và `docs/DASHBOARD_SETUP.md` mục 6 |
| Thêm file nguồn | thêm tay vào `SRCS` (và `INCLUDE_DIRS` nếu là thư mục mới) của `main/CMakeLists.txt` |

## 5. Tạm thời hoặc chưa kiểm

- `LED_RGB_IO_PIN` chưa dò (lệnh `led 38` / `led 48`), nên LED trạng thái chưa chạy.
- ES35-SW: bảng thanh ghi lấy từ bài EPCB trên web, chưa đối chiếu manual [ASSUMPTION].
- Broker cho phép ẩn danh, chưa TLS: không dùng ngoài mạng lab.
- Vai trò node / gateway và ESP-NOW là cầu tạm khi chưa có mạch, ngoài brief.
