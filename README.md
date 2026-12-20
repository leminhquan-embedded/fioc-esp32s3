# fioc-esp32s3: firmware Field I/O Controller (ĐA2)

Firmware ĐA2, tự viết trên ESP-IDF v5.5.3 cho ESP32-S3 DevKit N16R8. Phần cứng theo schematic v2 (04/12/2026).

- Thiết kế hệ thống, quyết định và lộ trình: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
- Kiểm tra gán chân: [docs/PINMAP_V2.md](docs/PINMAP_V2.md)
- Bản đồ code (file nào làm gì): [docs/CODE_MAP.md](docs/CODE_MAP.md)
- Các bước thử trên board v2: [docs/BRINGUP_V2.md](docs/BRINGUP_V2.md)

Thư mục tổ chức theo mẫu gateway lite (`../iec-esp32-s3-lite`) mà mentor EPCB yêu cầu, nhưng **không chép code** từ mẫu đó và **không dùng `rk`** (người dùng chốt 13/12/2026). `docs/RK_KERNEL.md` chỉ còn là tài liệu đọc hiểu mẫu.

## Trạng thái

| Hạng mục | Mức |
|---|---|
| Build | **OK** (14/12/2026, 0.2.0, ESP-IDF 5.5.3, app 0x10c670 B, phân vùng factory còn trống 74 %) |
| Test thư viện trên PC | Đạt (4 thư viện, `test/`) |
| Chạy trên board v2 | **Đã nạp 2 board** (18–19/12): RS485 ES35, AI1, ESP-NOW node → gateway, MQTT lên Mosquitto đều chạy. Kết quả và lỗi đã sửa ở `docs/BRINGUP_V2.md` mục "Kết quả" |

Đã có code (chưa kiểm chứng trên phần cứng):
- AI 4–20 mA qua ADS1115: đọc không chặn, lọc, NE43, hiệu chuẩn 2 điểm lưu NVS.
- DI chống dội + đếm.
- DO có FSM khóa lỗi (reset bằng lệnh) và failsafe khi mất broker.
- Process image + hàng đợi sự kiện (`task_fio`, nhịp 10 ms, có đo chu kỳ).
- Ethernet W5500 + Wi-Fi: cắm cáp thì dùng Ethernet, rút cáp thì chuyển sang Wi-Fi.
- SNTP, MQTT (data / event / cmd / ack / LWT).
- Modbus RTU đọc ES35-SW; ESP-NOW node / gateway (cầu tạm, ngoài brief).

Chưa làm: bảng poll Modbus nhiều slave, đệm dữ liệu khi mất mạng, MQTT TLS.

## Build và nạp

Từ shortcut "ESP-IDF 5.5 PowerShell":

```powershell
idf.py build
```

```powershell
idf.py -p COM5 flash monitor
```

Từ PowerShell thường hoặc terminal của Claude (script tự nạp môi trường IDF):

```powershell
.\tools\idf.ps1 build
```

- Cổng: cắm cổng **UART** (chip CH343) của DevKit để có console. Cổng **USB** (native) chỉ nhận log phụ.
- **Board v2:** không cắm USB trong lúc board đang cấp VIN (`docs/PINMAP_V2.md` mục 5, câu 1).
- Cấu hình mặc định nằm ở `sdkconfig.defaults`. `sdkconfig` không được commit: muốn đổi cấu hình lâu dài thì sửa `sdkconfig.defaults`, xoá `sdkconfig`, rồi build lại.

## Cấu trúc

```text
main/
  sys/          io_cfg (bảng chân, IO an toàn, bus), sys_cfg (NVS, lý do reset, heap)
  drivers/      digital_in/ bts5210/ ads1115/ ethernet/ rs485/ led_rgb/   (chỉ nói chuyện với phần cứng)
  libraries/    loop_4_20/ do_fsm/ debounce/ modbus_rtu/                  (thuần C, test trên PC)
  app/          task_list + 5 task, app_* (logic), shell_* (lệnh console)
test/           test PC cho libraries/
docs/           ARCHITECTURE, CODE_MAP, BRINGUP_V2, PINMAP_V2, ...
tools/idf.ps1   chạy idf.py ngoài shortcut ESP-IDF
partitions.csv  nvs 64 KB + factory 4 MB, không OTA
```

- Thêm file `.c` mới thì phải thêm tay vào `SRCS` (và thư mục vào `INCLUDE_DIRS`) trong `main/CMakeLists.txt`. CMake không tự quét.
- Thêm task: thêm ID vào enum trong `task_list.h`, rồi thêm một dòng cùng thứ tự vào `app_task_table[]` (stack và TCB tĩnh). `task_create_table()` từ chối nếu thứ tự lệch.

## Lệnh console (`fioc>`)

| Lệnh | Việc |
|---|---|
| `help` | Danh sách lệnh |
| `info`, `tasks`, `pins`, `reboot` | Phiên bản / heap; bảng task và stack còn trống; bảng chân; khởi động lại |
| `fio [set <khóa> <giá trị> \| reset]` | Process image, cấu hình Field I/O (NVS `fio`), chu kỳ `task_fio` |
| `ai [cal <1\|2> lo\|hi <mA> \| reset]` | AI: mA, raw, trạng thái NE43; hiệu chuẩn 2 điểm |
| `do [<1\|2> <on\|off\|reset>]` | DO qua FSM: bật, tắt, xóa khóa lỗi |
| `di`, `st` | Mức thô chân DI; mức thô IN / ST của BTS5210G |
| `i2cscan` | Quét bus I2C; ADS1115 ở 0x48 |
| `led <38\|48>` | Dò chân LED RGB của DevKit |
| `net [eth <on\|off> \| back <s> \| sntp <server>]` | Đường mạng đang dùng, Ethernet, Wi-Fi, giờ SNTP |
| `wifi [set <ssid> [mật khẩu]]`, `mqtt [set <uri> \| id <dev_id>]` | Cấu hình mạng (lưu NVS, cần reboot) |
| `role`, `node`, `mb`, `espnow`, `rs485` | Cảm biến ES35-SW, Modbus, ESP-NOW, RS485 thô |

Trạng thái sau reset: DO1 / DO2 tắt (qua FSM, không khôi phục trạng thái cũ); W5500 giữ reset cho tới khi driver ethernet tiếp quản; RS485 TX ở mức nghỉ 1. Task watchdog bật panic: `task_fio` hoặc `task_life` treo quá 5 s thì chip reset.

## Gán chân

Nguồn duy nhất trong code là `main/sys/io_cfg.h`, chép theo schematic v2 (`50_HARDWARE/IEG-ESP32S3-DA2/IEG-ESP32S3/Quan Gateway_v2.pdf`, 04/12/2026). Bảng kiểm từng chân nằm ở `docs/PINMAP_V2.md`.

Đổi chân chỉ cần sửa khối "1. BẢNG CHÂN" ở đầu `io_cfg.h`; code nơi khác chỉ dùng tên `xxx_IO_PIN`. Chân không nối thì đặt `GPIO_NUM_NC`. Thêm chân mới thì thêm cả một dòng vào `IO_PIN_LIST`.

Kiểm tra tự động:
- **Lúc build:** chân thuộc vùng cấm (GPIO0, 19/20, 26–37, 43/44) thì build báo `static assertion failed` kèm tên chân. Đã thử ngày 04/12 bằng cách gán LED_RGB vào GPIO36.
- **Lúc chạy:** `io_init` dò hai tín hiệu trùng một GPIO, in `trùng chân GPIOx: A và B` rồi dừng trước khi cấu hình chân nào. Phần này chưa thử trên board.

| Ngày | Thay đổi | Theo |
|---|---|---|
| 28/11/2026 | Bảng đầu tiên | HW README 27/11 |
| 28/11/2026 | Bỏ `RS485_DE` (GPIO48): RS485 đổi sang module TTL-RS485 V1 tự đổi chiều. Ethernet đổi sang module W5500 mini 3.3 V, chân giữ nguyên [ASSUMPTION] | Người dùng báo; HW README chưa cập nhật |
| 04/12/2026 | Thay toàn bộ theo schematic v2. Bỏ AI_DIS, VEXC / ISENSE, SENS_EN, DO_FAULT, LED / buzzer / nút, RTC. Thêm DO_ST riêng từng kênh, ADS_RDY. File chân chuyển từ `board_pins.h` sang `main/sys/io_cfg.h` | `Quan Gateway_v2.pdf`, `docs/PINMAP_V2.md` |
| 18/12/2026 | Đảo RS485: TX = GPIO14, RX = GPIO13 | Thử trên board v2: chân cũ nhận 0 byte, đảo xong đọc được ES35-SW. `docs/PINMAP_V2.md` |

## Git

Repo riêng, `core.autocrlf=false`, file mới dùng LF. Thư mục cha `TotNghiepThoi` không phải repo git.
