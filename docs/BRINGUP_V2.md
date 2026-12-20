# Bring-up board v2 (Quan Gateway) với firmware 0.2.x

Viết ngày 14/12/2026, ngày mạch về. Firmware build OK nhưng **chưa nạp lên board lần nào**: mọi kết quả "kỳ vọng" dưới đây là dự đoán từ code và datasheet. Làm theo thứ tự, hỏng ở bước nào thì dừng ở bước đó, chép log gửi lại.

Phần cứng tham chiếu: `PINMAP_V2.md` (bảng chân, mục 7 là các điểm cần kiểm khi mạch về).

## 0A. Đo thông mạch trước khi cấp nguồn lần đầu

Thêm ngày 17/12/2026, sau khi hàn xong. Net lấy từ netlist trong `Quan Gateway_PCB.PcbDoc` (53 net, đọc bằng `50_HARDWARE/_gen/tools/v2_pcb_nets.py`), là file đã dùng xuất Gerber. [VERIFIED trên file] Giá trị điện trở kỳ vọng là tính tay từ schematic, đo trên mạch có đường song song nên lệch khoảng ±10 % là bình thường. [tính tay, chưa đo]

Ghi chú: `schdoc_net.py` đọc `Power.SchDoc` / `Main.SchDoc` báo hở C8, C9, U6-3, U2-1/2/7, CN1-2, nhưng netlist PCB có đủ các nối này. Đây là giới hạn của script, không phải lỗi mạch.

**Điều kiện đo:** không cấp nguồn, **rút DevKit**. Nếu U2 (W5500) và CM1 (RS485) cắm qua socket thì đo một lần khi rút, một lần khi cắm. Đặt que đo lên **chân linh kiện**, không đặt lên pad, để bắt mối hàn nguội.

### T1. Nhìn chiều linh kiện và cầu thiếc

| Linh kiện | Kiểm |
|---|---|
| D10 (SS54), D7 (DSK34W), D5/D6 (SMAJ5.0A) | Vạch cathode đúng silkscreen |
| U3 ADS1115 (MSOP-10, bước 0,5 mm) | Chấm chân 1, không cầu thiếc |
| U5 BTS5210G, U7 TPS54335A, U4/U6 PC817 | Chấm chân 1; pad tản nhiệt dưới U7 đã hàn |
| D1–D4 BAV99 | Không xoay |

### T2. Chập giữa các rail (quan trọng nhất)

Thang Ω, không dùng thang bíp; đợi tụ nạp vài giây rồi đọc. **Dưới 100 Ω thì dừng, không cấp nguồn.**

| Đo giữa | Kỳ vọng | Lý do |
|---|---|---|
| CN4-1 (+VIN) ↔ CN4-2 (GND) | Que đỏ ở +VIN: vài trăm kΩ, tăng dần; đảo que: OL | Qua D10 → R17 220k + R20 43,2k; đảo que D10 chặn [INFERRED] |
| Cathode D10 (U7-2) ↔ GND | ≈ 200–265 kΩ | R17 + R20 |
| +3V3 (L1-2) ↔ GND | Từ vài kΩ trở lên, tăng dần | Phân áp R18+R19+R25 ≈ 132 kΩ, IC, tụ. **< 100 Ω là chập** |
| CN3-1 (+VOUT) ↔ GND | Cao | Không có đường trực tiếp xuống GND |
| +VIN ↔ +3V3, +VIN ↔ +VOUT, +VOUT ↔ +3V3 | Không chập (> vài kΩ) | Ba rail không nối nhau |
| CN3-6 (OUTPUT1), CN3-5 (OUTPUT2) ↔ GND và ↔ +VOUT | Không chập | Chập là cầu thiếc ở U5 |

### T3. Thông mạch rail (thang bíp, < 1 Ω)

GND chủ yếu đi qua vùng phủ đồng, phần này chưa so với Gerber nên phải đo thật.

- **GND:** CN4-2 tới CN3-2, CN2-5, header DevKit J1-22 / J3-1 / J3-21 / J3-22, U3-1, U3-3, U5-2, U5-11, U7-4, U2-1, U2-2, U2-7, CM1-4, U4-3, U6-3, R26-2, R27-2.
- **+3V3:** L1-2 tới J1-1, J1-2, U3-8, U2-8, U2-9, CM1-1, chân 2 của D1–D4.
- **+VIN:** CN4-1 ↔ anode D10.
- **+VOUT:** CN3-1 tới F3-1, R7-1, R14-1, anode D7.
- **Vbb:** F3-2 tới U5-1, U5-7, U5-8, U5-14.

### T4. Header DevKit tới IC (thang bíp)

| Header | Tới | Header | Tới |
|---|---|---|---|
| J1-4 | U2-5 (CS) | J1-17 | U3-9 (SDA) |
| J1-5 | U2-4 (SCK) | J1-18 | U3-10 (SCL) |
| J1-6 | U2-3 (MOSI) | J3-18 | U3-2 (RDY) |
| J1-16 | U2-12 (MISO) | J1-19 | CM1-3 (RXD) |
| J1-15 | U2-11 (RST) | J1-20 | CM1-2 (TXD) |
| J3-5 | U2-6 (INT) | J1-7 | U4-4 |
| J1-12 | U5-3 (IN1) | J1-8 | U6-4 |
| J1-10 | U5-5 (IN2) | | |

Ngõ ra hiện trường: CN3-6 ↔ U5-12/13, CN3-5 ↔ U5-9/10, CN3-3 ↔ U4-2, CN3-4 ↔ U6-2, CN1-1 ↔ CM1-7 (A), CN1-2 ↔ CM1-6 (B), CN1-3 ↔ CM1-5. Đo thêm CN1-3 ↔ CN4-2 và ghi có / không (mục P5).

### T5. Giá trị điện trở trên mạch

| Đo | Kỳ vọng |
|---|---|
| J1-17 ↔ +3V3, J1-18 ↔ +3V3 | 4,7 kΩ (R24, R23) |
| J3-18 ↔ +3V3 | 10 kΩ (R28; OL nghĩa là R28 chưa hàn) |
| J1-7 ↔ +3V3, J1-8 ↔ +3V3 | 10 kΩ (R8, R15) |
| J1-11 ↔ U5-4, J1-9 ↔ U5-6 | 12,4 kΩ (R12, R13) |
| J1-11 ↔ +3V3 | ≈ 24,8 kΩ (R12 + R10) |
| CN2-3 (I1−) ↔ GND, CN2-2 (I2−) ↔ GND | ≈ 0 Ω (R26, R27) |
| CN2-4 (I1+) ↔ CN2-3 (I1−) | 100 Ω + điện trở PTC F1 (tra datasheet) |
| U7-8 (RT) ↔ GND | ≈ 143 kΩ |
| U7-7 (EN) ↔ GND | ≈ 36–43 kΩ |

### T6. Chiều diode (thang diode)

| Que đỏ → que đen | Kỳ vọng |
|---|---|
| CN4-1 → cathode D10 | 0,2–0,4 V; đảo que OL |
| CN3-1 → CN2-6 (D7) | 0,2–0,4 V; đảo que OL |
| GND → U3-4 (AIN0), tương tự U3-5/6/7 | ≈ 0,6 V (BAV99 dưới) |
| U3-4 → +3V3, tương tự | ≈ 0,6 V (BAV99 trên); hai chiều ngược lại OL |
| R7-2 → CN3-3 (LED U4); R14-2 → CN3-4 (LED U6) | ≈ 1,0–1,2 V |

### T7. Cấp nguồn lần đầu

- Nguồn bàn 12 V, giới hạn dòng ≈ 100 mA, chỉ cấp CN4; **chưa cắm DevKit, chưa cấp CN3**.
- Đo +3V3: 3,30–3,36 V. Dòng chạm giới hạn hoặc linh kiện nóng thì rút nguồn ngay.
- Đạt thì làm tiếp mục 0 (P1–P5).

## 0. Trước khi cắm DevKit vào board

| # | Làm | Kỳ vọng | Nguồn |
|---|---|---|---|
| P1 | Kiểm R28 (10 kΩ kéo lên ADS_RDY) đã hàn | có | `PINMAP_V2.md` mục 7 dòng 4. Firmware vẫn bật pull-up trong chip, nhưng R28 cho mép xuống sạch hơn |
| P2 | Hàn C10, C11 (ngõ ra buck) loại 22 µF nếu có | | mục 7 dòng 1: 4,7 µF nhỏ hơn mạch mẫu TI |
| P3 | Cấp VIN vào CN4 **≥ 9 V, ≤ 24 V**, **chưa cắm DevKit**. Đo +3V3 | 3,30–3,36 V (R25 31,6 kΩ cho 3,33 V) | mục 7 dòng 3: buck khởi động ở ~7,6 V; không cấp 5 V |
| P4 | Cấp +VOUT (nguồn hiện trường 12 V hoặc 24 V) vào **CN3-1** | DI, DO, vòng 4–20 mA cần +VOUT; board không tự tạo +VOUT | mục 7 dòng 2 |
| P5 | Đo thông mạch CN1-3 với GND board (qua module RS485) | ghi lại có / không | mục 7 dòng 6 |

**Quy tắc nguồn khi nạp code** (`PINMAP_V2.md` mục 5 câu 1): buck đưa +3V3 vào chân 3V3 của DevKit, nên **không cắm USB trong lúc VIN đang cấp**. Cách làm an toàn:
- Nạp code bằng USB khi đã rút VIN. Khi đó DevKit tự cấp 3V3 cho cả board qua LDO của nó; W5500 và ADS1115 chạy được, nhưng DO, DI và AI không chạy vì thiếu +VOUT.
- Thử phần hiện trường bằng VIN + VOUT, xem log qua một USB-UART rời nối vào TX/RX của UART0, hoặc chấp nhận không có log.

## 1. Nạp và boot

```powershell
cd C:\Users\Admin\Documents\Me\TotNghiepThoi\60_FIRMWARE\fioc-esp32s3
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/idf.ps1 -p COMx flash monitor
```

Log boot kỳ vọng (thứ tự):
- `io_cfg: io init OK`
- `app_fio: DI chống dội 3 x 10 ms, AI lọc 4 mẫu, DO failsafe 30 s (off/off), phát hiện hở tải tắt`
- `eth_w5500: W5500 OK, MAC ...`. Nếu thay vào đó là `cài driver W5500 lỗi` thì xem mục 4.
- `fio_ai: ADS1115 0x48 OK`
- `[vai trò] ...`, rồi prompt `fioc>`

| # | Lệnh | Kỳ vọng |
|---|---|---|
| B1 | `info` | firmware `fioc-esp32s3 0.2.x`, flash 16 MB, reset POWERON |
| B2 | `tasks` | 5 task: task_fio, task_life, task_console, task_cloud, task_node; cột "stack trống nhỏ nhất" > 500 B |
| B3 | `pins` | khớp bảng `PINMAP_V2.md` mục 1 |
| B4 | `i2cscan` | `0x48 (ADS1115)` |
| B5 | `led 38`, rồi `led 48` | LED đổi đỏ, xanh lá, xanh dương ở **một** trong hai chân. Ghi lại chân đó; mình đặt `LED_RGB_IO_PIN` cho |

## 2. Field I/O

### DI (cần +VOUT)

| # | Làm | Kỳ vọng |
|---|---|---|
| D1 | `di` khi để hở IN1 / IN2 | `off (GPIO mức 1)` |
| D2 | Nối IN1 xuống GND (tiếp điểm khô), `di` | `DI1: ON (GPIO mức 0)`; log `event {"type":"di","ch":1,"on":true,...}` |
| D3 | Bật / tắt tiếp điểm 10 lần, `fio` | `DI đếm sườn lên` tăng đúng 10 |

### AI 4–20 mA (cần +VOUT hoặc nguồn dòng chuẩn)

| # | Làm | Kỳ vọng |
|---|---|---|
| A1 | Để hở cả hai kênh, `ai` | `ADS1115: OK`, AI ≈ 0 mA, `st OPEN_WIRE`; `RDY không báo` = 0 (nếu tăng: kiểm R28 / dây RDY) |
| A2 | Cấp 4, 12, 20 mA vào kênh 1 (nguồn dòng chuẩn, hoặc transmitter + đồng hồ đo nối tiếp), `ai` | sai lệch so với đồng hồ ghi vào bảng kết quả; `st OK` |
| A3 | Hiệu chuẩn: cấp đúng 4,000 mA → `ai cal 1 lo 4.0`; cấp 20,000 mA → `ai cal 1 hi 20.0`; lặp cho kênh 2 | `đã ghi. Hệ số ... gain ~1`; lặp lại A2 thì sai lệch nhỏ hơn |
| A4 | Cấp 3,0 mA / 20,8 mA / 22 mA | `OPEN_WIRE` / `OVER_RANGE` / `SHORT`, mỗi lần đổi có `event {"type":"status","pt":"AI1",...}` |

1 LSB của ADS1115 ở ±4,096 V qua shunt 100 Ω là 1,25 µA. Tính tay từ datasheet TI SBAS444, chưa đo.

### DO (cần +VOUT; tải ≤ 1 A mỗi kênh)

Đường OUTPUT1/2 chỉ rộng 0,381 mm, chịu khoảng 1,2 A theo ước tính (`PINMAP_V2.md` mục 7 dòng 8). Thử với tải nhỏ như đèn hay relay, **không chập ngõ ra**: giới hạn dòng của BTS5210G cao hơn nhiều so với cầu chì F3 (3 A) và bề rộng đường mạch.

| # | Làm | Kỳ vọng |
|---|---|---|
| O1 | `do` | `DO1: OFF ... st OK` cả hai kênh (DO luôn OFF khi boot) |
| O2 | `do 1 on`, đo OUTPUT1 | ≈ +VOUT; `st` (lệnh `st`) mức 1 -> OK |
| O3 | `do 1 off` | ≈ 0 V |
| O4 | **Giả lập lỗi, không chập tải:** đang `do 1 on`, nối tạm net `IO18_OUT1_ST` (chân GPIO18 trên header DevKit) xuống GND qua 1 kΩ trong ~1 s | log `DO1 quá tải / quá nhiệt: khóa`, `do` báo `FAULT`, OUTPUT1 về 0 V, `event status OVERLOAD`; `do 1 on` báo `đang khóa lỗi, cần reset` |
| O5 | Bỏ dây, `do 1 reset`, `do 1 on` | về OFF rồi bật lại được |
| O6 | `reboot` khi đang ON | sau boot DO OFF |

## 3. Mạng

Cấu hình (lưu NVS, cần `reboot`):

```
wifi set "<SSID 2.4 GHz>" "<mật khẩu>"
mqtt set mqtt://<IP laptop>:1883
reboot
```

Broker trên laptop theo `TEST_DEVKIT.md` mục 4; xem bản tin bằng `mosquitto_sub -h 127.0.0.1 -t "fioc/#" -v`.

| # | Làm | Kỳ vọng |
|---|---|---|
| N1 | Không cắm cáp, `net` | `đang dùng : wifi`; broker thấy `fioc/dev01/status online fw=... net=wifi ...` và `data` mỗi 1 s |
| N2 | Sau ≤ 1 phút, `net` | `giờ : 2026-...` (SNTP); `data` có `"tv":true` |
| N3 | Cắm cáp LAN (cùng router) | `Ethernet link UP`, `Ethernet có IP ...`, sau 5 s `đổi đường mạng: wifi -> eth`, `event {"type":"net","path":"eth",...}` |
| N4 | Rút cáp | ngay lập tức `eth -> wifi`, MQTT nối lại; ghi thời gian từ lúc rút tới `event net` (dùng `t` trong event và log) |
| N5 | `mosquitto_pub -t fioc/dev01/cmd -m '{"id":"t1","op":"do_set","ch":1,"on":true}'` | `ack {"id":"t1","result":"ok"}`, `event do ... "src":"mqtt"` |
| N6 | Đang có lệnh N5, tắt broker > 30 s | log `DO1 failsafe: mất broker quá 30 s, tắt`; bật broker lại thấy `event do ... "src":"failsafe"` |
| N7 | `{"id":"t2","op":"do_reset","ch":1}` khi DO1 đang khóa lỗi | `ack ok`, DO1 về OFF |

## 4. Nếu W5500 lỗi

- Log `cài driver W5500 lỗi`:
  - Kiểm module đã cắm đúng chiều chưa (U2, 2 × 6).
  - Đo 3V3 tại chân 8/9 của module.
  - Chân SPI: CS GPIO4, SCK GPIO5, MOSI GPIO6, MISO GPIO10, INT GPIO2, RST GPIO9.
- Tạm bỏ Ethernet để làm tiếp các phần khác: `net eth off`, rồi `reboot`.

## 5. Modbus (ES35-SW, vai trò standalone)

Theo `TEST_DEVKIT.md` mục 0 và mục 5 bước C, D: `role standalone`, `reboot`, `mb read 1 3 0 2`, `node`.

## 6. Đo cho báo cáo

| Đại lượng | Lệnh / cách |
|---|---|
| Chu kỳ task_fio lớn nhất, thời gian xử lý lâu nhất, số lần trễ nhịp | `fio` (xóa bằng `fio reset`), đọc sau 1 giờ chạy có Wi-Fi + MQTT |
| Thời gian chuyển đường Ethernet ↔ Wi-Fi | N3, N4: `t` của các event / log |
| Sai số AI trước / sau hiệu chuẩn | A2, A3 |
| Stack còn trống | `tasks` |

## Kết quả (điền khi chạy)

| Bước | Ngày | Kết quả | Ghi chú |
|---|---|---|---|
| M1 `info`, M2 `role` | 18/12/2026 | Đạt | Board A (node) COM18, MAC 98:C3:77:AC:9D:90; board B (gateway) COM19, MAC 1C:E4:CB:DD:18:D0 |
| M3 `mb read 1 3 0 2` (ES35-SW) | 18/12/2026 | Đạt sau khi đảo chân | Ban đầu nhận 0 byte: nhãn TX/RX của CM1 trên schematic ngược. Đảo thành TX = GPIO14, RX = GPIO13 (`io_cfg.h`, `PINMAP_V2.md`), đọc được 28.1 °C / 46.2 %RH |
| A1 `ai` với cảm biến DO ES-DO-WT-01 | 18/12/2026 | Đạt (chưa đối chiếu VOM) | AI1 12.447 mA, raw 9958, `st OK`; AI2 `OPEN_WIRE` (bỏ trống). Chưa hiệu chuẩn (A3) |
| ESP-NOW node → gateway | 18/12/2026 | Đạt | Gói v2 (ES35 + AI1/AI2) mỗi ~2 s |
| MQTT gateway → Mosquitto | 19/12/2026 | Đạt sau khi sửa lỗi 1 | `fioc/node01/data` có TEMP, HUM, AI1, AI2; `fioc/dev01/status` và `fioc/node01/status` = online |
| STALE (rút / nạp lại node A) | 19/12/2026 | Đạt | Khoảng 10 s sau khi mất gói: `fioc/node01/status offline`, event `online:false`, mọi điểm `STALE`, `v:null`. Node lên lại: `online`, `seq` đếm lại từ 0 |
| Chạy dài node → gateway → Mosquitto | 19/12/2026 01:57 → 17:35 (~15 h 38 min) | Đạt | Đọc từ `mosquitto_sub` (`sub.log`) và `broker.log`: 28 150 gói `node01/data`, `seq` không reset (board không tự khởi động lại), không khoảng trống > 6 s, gateway nối broker một lần duy nhất (không `disconnected`). TEMP 26.4–31.5 °C, HUM 34.3–57.2 %RH, AI1 11.27–12.50 mA, đều `OK`. Thời điểm `t` của node là uptime (`tv:false`), chưa có giờ thật |
| N3 cắm cáp LAN (board B, cùng router) | 20/12/2026 | Đạt | Cáp tiếp xúc chập chờn lúc cắm: `link up/down` 4 lần trong khoảng 40 s (uptime 33 162 → 33 202 s) mà firmware không đổi đường. Có IP `192.168.1.3` lúc 33 223 691 ms, **5,08 s sau** (33 228 771 ms) `đổi đường mạng: wifi -> eth`, MQTT nối lại qua `eth` trong **~60 ms**. `seq` của `node01/data` (61171 → 61197) và `dev01/data` (33296 → 33349) liên tục, ESP-NOW không rớt gói sau khi đổi |
| N4 rút cáp LAN | 20/12/2026 | Đạt | `link down` lúc 34 096 498 ms, `eth -> wifi` sau **73 ms**, `đã nối broker` qua Wi-Fi sau **3,06 s**, `node01 online` sau 3,18 s |
| T-NET-1 chu kỳ `data` | 19/12 01:57 → 20/12 13:32 | Đạt | Từ nhãn `t` (SNTP, `tv:true`) của `DO1` trong 125 912 cặp `dev01/data` liên tiếp (`sub.log`): trung bình 999,99 ms, độ lệch chuẩn 0,73 ms, 99,98 % trong 1000 ± 10 ms, min 844 ms, max 1003 ms. Script: `70_VIET_BAO_CAO/data/phan_tich_sub_log.py` |
| T-NET-1 RTT lệnh MQTT | 20/12/2026 ~13:20 | Đạt | 100 lệnh `{"op":"rtt_probe"}` vào `fioc/dev01/cmd` từ laptop, chờ `ack rejected "unsupported op"` (không đụng DO), gateway đang ở Wi-Fi: min 11,3 / trung vị 16,2 / p95 60,9 / max 115,8 ms, 0 mất. Script: `70_VIET_BAO_CAO/data/rtt_probe.py` |
| Chạy dài (tiếp) | 19/12 01:57 → 20/12 13:32 (~35 h 34 min) | Đạt | 63 844 gói `node01/data`, `seq` không reset; khoảng trống > 6 s: 11 s (02:40), 370 s (11:50, Mosquitto treo), 7 s (12:06, rút LAN). Gateway tự nối lại broker 1 lần lúc 02:34 (broker: `session taken over`, ~5 s không có bản tin, chưa rõ nguyên nhân). TEMP 25,5–32,5 °C, HUM 34,3–81,3 %RH, AI1 11,11–12,50 mA, đều `OK` |
| DRC Altium (bản sao PcbDoc) | 20/12/2026 | Đạt về điện | Altium Designer 24.1.2: các luật clearance 0,2 mm, short, un-routed, width, hole, net antennae, height đều 0 vi phạm. 392 vi phạm sản xuất: 15 Minimum Solder Mask Sliver (ADS1115 bước 0,5 mm, điện trở nhỏ), 377 Silk To Solder Mask. Báo cáo: `70_VIET_BAO_CAO/data/drc_quan_gateway_v2_2026-12-20.drc` |
| T-DASH-3 (rút/cắm dây AI1, alarm ThingsBoard) | 20/12/2026 | Đạt | Rút dây: `OPEN_WIRE` (0,006 mA) đến Mosquitto 13:37:50 (seq 64427), alarm `AI1 lỗi` Major tạo 13:37:52. Cắm lại: `OK` (11,49 mA) 13:40:34 (seq 64509), alarm tự Cleared (start 13:37:50, duration 2 min 46 s). Một lần thử; ảnh `70_VIET_BAO_CAO/figures/thingsboard_alarm_ai1.png`. |
| OPEN_WIRE AI1, đối chiếu VOM / hiệu chuẩn AI, DI/DO | | Chưa thử | |

### Lỗi firmware tìm thấy khi bring-up

| # | Ngày | Triệu chứng | Nguyên nhân | Sửa |
|---|---|---|---|---|
| 1 | 19/12/2026 | Gateway có Wi-Fi, có IP, ping được laptop nhưng không bao giờ nối broker; log không có dòng `nối broker qua ...`, broker không thấy kết nối từ board | `app_net_ifname()` (`app_net.c`) đòi buffer ≥ 8 byte, còn `ifr_name` mà `app_mqtt.c` đưa vào chỉ có `IFNAMSIZ` = 6 byte [VERIFIED `lwip/netif.h`: `NETIF_NAMESIZE 6`]. Hàm luôn trả false, `app_mqtt_tick()` thoát lặng lẽ nên client MQTT không được tạo. Lệnh `net` dùng buffer 8 byte nên vẫn in đúng `st2`, che mất lỗi | So độ dài tên thật (`strlen(name) >= out_size`) thay vì so cỡ buffer. Kiểm trên board B: nối broker ngay sau khi nạp |
| 2 | 19/12/2026 | Gateway in `event {"type":"node",...,"online":true}` mỗi 2 s khi chưa nối broker | `publish_status()` (`app_node.c`) đặt `status_pub = online && app_mqtt_connected()`; khi chưa nối broker cờ luôn false nên mỗi gói ESP-NOW đều gửi lại status + event | Trong `app_node_on_packet()` chỉ gửi lại status khi node vừa online, hoặc khi đã nối broker mà status chưa lên; lúc broker nối lại thì `app_node_tick()` gửi |

### Lỗi môi trường (laptop, không phải firmware)

| # | Ngày | Triệu chứng | Nguyên nhân | Cách xử lý |
|---|---|---|---|---|
| E1 | 20/12/2026 | Board B đang nối broker (qua Wi-Fi hoặc `eth`) thì báo `No PING_RESP` / `transport_read(): EOF`, rồi nối lại thất bại đều đặn mỗi 15 s với `mqtt_message_receive() returned 0` hoặc `select() timeout`. Ping tới board vẫn 0% mất (51/51) | Cửa sổ CMD chạy `mosquitto.exe ... -v` bị **tạm dừng** vì console (QuickEdit) khi bị click chuột. Log Mosquitto ngừng từ 11:50:44 đến 11:56:48 (6 phút 4 giây), bung ra hết khi bấm Ctrl+C. `netstat` lúc đó có 11 kết nối từ board ở trạng thái `CLOSE_WAIT` mà broker không đóng [INFERRED từ log, khớp mốc thời gian phía board] | Không click vào cửa sổ Mosquitto; chạy không `-v` và thu nhỏ: `start "mosquitto" /min mosquitto.exe -c fioc.conf`. Mất dữ liệu khoảng 6 phút ở phía ThingsBoard lần này |
| E2 | 20/12/2026 | `netstat` thấy hai tiến trình nghe cổng 1883 (`0.0.0.0` PID khác và `127.0.0.1` PID khác): service Mosquitto tự bật lại. Board nối vào một broker, Node-RED vào broker kia nên Node-RED không nhận gì | Service Windows `mosquitto` có thể tự khởi động lại, cùng cổng với bản chạy bằng `fioc.conf` | `sc config mosquitto start= disabled` (CMD quyền Admin), đã chạy 20/12/2026 |

Quan sát thiết kế (chưa phải lỗi, chưa sửa): `app_net_tick()` chỉ chọn đường mạng theo link và IP. Nếu Ethernet còn link nhưng MQTT không tới được broker thì board vẫn ở lại trên `eth`, không tự quay về Wi-Fi. Cần fallback theo trạng thái MQTT nếu sau này triển khai thật.
