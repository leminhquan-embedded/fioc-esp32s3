# Kiểm tra gán chân: schematic v2 (04/12/2026)

Nguồn: `50_HARDWARE/IEG-ESP32S3-DA2/IEG-ESP32S3/Quan Gateway_v2.pdf`, bản PDF xuất từ Altium ngày 04/12/2026, gồm 3 trang (`Main.SchDoc`, `Power.SchDoc`, layout PCB), tác giả "TAM CO DIEN TU".

**Cập nhật 11/12/2026:** đã có file Altium gốc của v2 ở `50_HARDWARE/Quan Gateway/00_Design_Source/Native_Project/Quan Gateway/` (`Main.SchDoc`, `Power.SchDoc`, `Quan Gateway_PCB.PcbDoc`). Netlist đọc từ `Main.SchDoc` (công cụ `50_HARDWARE/_gen/tools/schdoc_net.py`) **khớp toàn bộ bảng 17 chân dưới đây**, và netlist trong `PcbDoc` khớp schematic (75 linh kiện). Bảng ban đầu đọc từ ảnh PDF nay đã được đối chiếu với netlist. [VERIFIED trên file Altium] Kết quả rà soát thêm ở mục 7.

Bản v2 khác hẳn bản 27/11 (`50_HARDWARE/IEG-ESP32S3-DA2/README.md`). Mọi chân đều đổi, và nhiều khối bị bỏ. Từ M0′ (04/12) firmware đã theo bảng này, trong `main/sys/io_cfg.h` (thay cho `board_pins.h` cũ).

## 1. Bảng chân v2

U1 là ESP32-S3-DevKitC-1 cắm header. Symbol ghi `N8R2`, còn board thật là N16R8; hai bản cùng thứ tự chân, xem mục 3.

| GPIO | Chân DevKit | Net | Hướng | Mức tích cực | Nối tới / ghi chú |
|---|---|---|---|---|---|
| 2 | J3-5 | `IO2_INT` | vào | 0 = có ngắt | W5500 INT (module U2 chân 6) |
| 4 | J1-4 | `IO4_CS` | ra | 0 = chọn | W5500 CS (U2-5) |
| 5 | J1-5 | `IO5_SCK` | ra | | W5500 SCLK (U2-4) |
| 6 | J1-6 | `IO6_MOSI` | ra | | W5500 MOSI (U2-3) |
| 10 | J1-16 | `IO10_MISO` | vào | | W5500 MISO (U2-12) |
| 9 | J1-15 | `IO9_RST` | ra | 0 = reset | W5500 RST (U2-11) |
| 11 | J1-17 | `IO11_SDA` | hai chiều | | ADS1115 SDA; kéo lên 4.7 kΩ (R23/R24) |
| 12 | J1-18 | `IO12_SCL` | ra | | ADS1115 SCL; kéo lên 4.7 kΩ |
| 21 | J3-18 | `IO21_ADS_RDY` | vào | 0 = xong chuyển đổi | ADS1115 ALERT/RDY, kéo lên 10 kΩ (R28) |
| 14 | J1-20 | `IO14_RS485_TX` | ra | | **Đảo 18/12/2026.** Schematic ghi GPIO13 → CM1 RXD, GPIO14 ← CM1 TXD; với chân đó `mb read` nhận 0 byte. Đảo trong firmware thì đọc được ES35-SW (28,1 °C / 46,2 %RH) [VERIFIED trên board v2]. Nhãn TX/RX của CM1 trên schematic ngược với module thật |
| 13 | J1-19 | `IO13_RS485_RX` | vào | | Xem dòng trên |
| 7 | J1-7 | `IO7_IN1` | vào | **0 = ON** | Collector PC817 (U4), kéo lên 10 kΩ (R8) |
| 15 | J1-8 | `IO15_IN2` | vào | **0 = ON** | PC817 (U6), kéo lên 10 kΩ (R15) |
| 8 | J1-12 | `IO8_OUT1_CTRL` | ra | 1 = bật | BTS5210G IN1 (U5-3) |
| 17 | J1-10 | `IO17_OUT2_CTRL` | ra | 1 = bật | BTS5210G IN2 (U5-5) |
| 18 | J1-11 | `IO18_OUT1_ST` | vào | **0 = lỗi** | BTS5210G ST1 (U5-4), nối tiếp 12.4 kΩ (R12), kéo lên 12.4 kΩ (R10) |
| 16 | J1-9 | `IO16_OUT2_ST` | vào | **0 = lỗi** | BTS5210G ST2 (U5-6), nối tiếp 12.4 kΩ (R13), kéo lên 12.4 kΩ (R11) |

Phần cứng không nối vào GPIO:

- **AI 4–20 mA:**
  - Kênh 1: I1+ → PTC F1 (MICROSMD005F) → shunt R5 100 Ω → I1−. I1− nối GND qua R26 0 Ω.
  - Kênh 2: tương tự, gồm F2, R6, R27.
  - Vào ADS1115 vi sai: AIN0–AIN1 (kênh 1) và AIN2–AIN3 (kênh 2). Mỗi chân qua 1 kΩ, tụ 10 nF vi sai và 100 nF, kẹp bằng BAV99 về GND / 3V3, TVS SMAJ5.0A.
  - Nguồn vòng (loop): CN2-6 lấy từ +VOUT qua diode D7 (DSK34W), dùng chung cho cả hai kênh, không bật/tắt được.
- **ADS1115** (U3, IC hàn trên mạch, không phải module): ADDR nối GND nên địa chỉ là 0x48. Datasheet TI ghi ADDR nối GND ứng với 1001000b. VDD = 3V3.
- **DI:** opto PC817, kiểu tiếp điểm kéo về GND.
  - Mạch: +VOUT → 4.7 kΩ → anode LED; cathode nối ra chân IN1 / IN2 của CN3. Song song có 10 kΩ và TVS SMAJ36CA.
  - Khi ngõ vào chập về GND, LED sáng và GPIO đọc 0.
  - [INFERRED] Ngõ vào chỉ nhận tiếp điểm khô hoặc cảm biến NPN, không nhận PNP 24 V.
- **DO:** BTS5210G (U5). Vbb lấy từ +VOUT qua cầu chì F3 (0466003, 3 A). OUTPUT1 / OUTPUT2 ra CN3.
- **RS485:** module CM1 cấp 3V3. A/B ra CN1 (3 chân). Tụ C14/C18 nằm ở VCC.
- **Ethernet:** module "Wiznet W5500 Lite" (U2), 12 chân, cấp **3V3**. Tụ C19/C20 nằm ở chân 3V3.
- **Nguồn:**
  - CN4 nhận +VIN → diode SS54 (D10; bản ghi cũ "SS34" là sai) → TPS54335A (buck) → +3V3.
  - +3V3 nối vào **chân 3V3** của DevKit (J1-1, J1-2). Chân 5V0 (J1-21) để trống.
  - Trên các trang PDF không có bộ nguồn nào tạo ra +VOUT. +VOUT có mặt ở CN3-1 và CN2-6 qua D7, nên rất có thể là nguồn hiện trường cấp từ ngoài vào. [INFERRED]
- **J1:** đầu SMA ("ATN SMA"). Chân 1 không nối vào đâu.

## 2. Chân còn trống trên DevKit

Tổng cộng 17 chân đã dùng: GPIO2, 4–18, 21.

| GPIO | Dùng được? | Ghi chú |
|---|---|---|
| 1, 3 | Có | Hai chân ADC1 duy nhất còn trống. GPIO3 là chân strapping JTAG, chỉ có hiệu lực khi eFuse đặt |
| 39, 40, 41, 42 | Có | Đề xuất dùng làm chân đánh dấu thời gian cho máy phân tích logic [RECOMMENDATION] |
| 47 | Có | |
| 38 / 48 | Một trong hai là LED RGB của DevKit | Espressif DevKitC-1: v1.1 dùng GPIO38, v1.0 dùng GPIO48. Bản clone chưa biết, kiểm khi bring-up |
| 0 | Chỉ đọc sau khi boot | Nút BOOT của DevKit; chân strapping |
| 45, 46 | Hạn chế | Chân strapping (VDD_SPI, boot mode): phải ở mức 0 lúc reset |
| 19, 20 / 43, 44 | Không | Native USB / UART0 console qua CH343 |
| 26–32, 33–37 | Không | Flash; octal PSRAM của N16R8 |

## 3. Kiểm theo ràng buộc ESP32-S3 và linh kiện

| # | Kiểm | Kết quả |
|---|---|---|
| 1 | Không dùng chân strapping (0, 3, 45, 46) | Đạt |
| 2 | Không dùng flash / PSRAM (26–37), USB (19/20), console (43/44) | Đạt. Symbol ghi N8R2 (PSRAM quad, GPIO35–37 còn dùng được), board thật N16R8 (35–37 bị PSRAM chiếm). v2 không dùng 35–37 nên chạy được trên cả hai |
| 3 | Mọi GPIO có trên header DevKitC-1 | Đạt. Số chân J1/J3 trên symbol khớp thứ tự DevKitC-1 v1.1 |
| 4 | ADC1 / ADC2 | Không có tín hiệu analog nào vào ADC của ESP32: AI đi qua ADS1115. Ràng buộc ADC1 không còn áp dụng |
| 5 | I2C có điện trở kéo lên ngoài | Đạt (4.7 kΩ) |
| 6 | ADS1115 ALERT/RDY có kéo lên | Đạt (10 kΩ). Datasheet TI ghi chân này cần pull-up cả khi dùng làm conversion-ready |
| 7 | SPI W5500 | Chân 4/5/6/10 không phải chân IO_MUX của SPI2, nên tín hiệu đi qua GPIO matrix, tốc độ tối đa thấp hơn. Đề xuất bắt đầu ở 20 MHz rồi thử tăng [ASSUMPTION, chưa tra giới hạn chính xác] |
| 8 | Mức logic BTS5210G IN | Đạt. Datasheet BTS5210G Rev 1.3: V_IN(T+) ≤ 2.5 V, V_IN(T−) ≥ 1.0 V. GPIO 3.3 V bật / tắt được |
| 9 | BTS5210G IN lúc ESP32 đang reset (GPIO thả nổi) | Datasheet ghi dòng vào khi OFF là 5–20 µA ở V_IN = 0.4 V, tức là IN có tải kéo xuống bên trong. Vậy thả nổi thì DO tắt [INFERRED]. Firmware vẫn kéo IN = 0 ngay đầu `bsp_init` |
| 10 | BTS5210G ST | Open drain, dòng 3.3 V / 12.4 kΩ ≈ 0.27 mA, thấp hơn mức 1.6 mA mà datasheet dùng để đo V_ST(low) ≤ 0.6 V. Firmware đọc: 1 = bình thường, 0 = lỗi |
| 11 | Xung đột với firmware | Bản M0 cũ (bảng 27/11) cho GPIO2 làm LED nhịp, trong khi trên v2 GPIO2 là ngõ ra INT của W5500, nên hai ngõ ra sẽ đánh nhau. **Đã hết từ M0′ (04/12):** GPIO2 là ngõ vào có pull-up. Không nạp bản build trước 04/12 lên board v2 |

## 4. So với `board_pins.h` cũ (bảng 27/11)

| Tín hiệu | 27/11 | v2 |
|---|---|---|
| LED_RUN / BUZZER / USER_BTN | 2 / 21 / 13 | Bỏ. Dùng LED RGB và nút BOOT của DevKit |
| DI1 / DI2 | 4 / 5 | **7 / 15** |
| DO1 / DO2 (lệnh) | 40 / 42 | **8 / 17** |
| DO trạng thái | DO_FAULT 41 (chung) | **ST1 18 / ST2 16** (riêng từng kênh) |
| Nguồn cảm biến SENS_EN | 39 | Bỏ |
| AI_DIS1 / AI_DIS2 | 45 / 46 | Bỏ |
| VEXC, ISENSE (ADC1) | 1, 3, 6, 8, 10 | Bỏ |
| ADS1115 RDY | không có | **21** |
| I2C SCL / SDA | 11 / 12 | **12 / 11** (đảo) |
| RS485 TX / RX | 17 / 18 | **13 / 14** |
| ETH MOSI / MISO / SCK / CS | 15 / 16 / 47 / 9 | **6 / 10 / 5 / 4** |
| ETH INT / RST | 14 / 7 | **2 / 9** |
| RTC PCF8563 | 0x51 | Bỏ |

## 5. Câu hỏi cho người vẽ mạch

Xếp theo mức ảnh hưởng.

1. **Cấp nguồn DevKit hai đường.** Theo user guide ESP32-S3-DevKitC-1, ba cách cấp nguồn (USB, chân 5V, chân 3V3) loại trừ nhau. v2 đưa +3V3 từ buck vào chân 3V3, nên khi cắm USB để nạp hoặc xem log trong lúc VIN đang cấp là trái khuyến cáo. Cần chốt cách làm khi debug: rút VIN khi cắm USB, thêm jumper / diode, hoặc chuyển buck sang 5 V rồi cấp vào chân 5V0.
2. **+VOUT lấy từ đâu, 12 V hay 24 V?** +VOUT nuôi DO (Vbb), DI và vòng 4–20 mA. Firmware không đo được +VOUT, nên không phát hiện được mất nguồn hiện trường; chỉ suy ra gián tiếp qua lỗi AI hoặc DI.
3. **Phát hiện hở tải của DO.** BTS5210G chỉ báo hở tải khi kênh đang **tắt** và V_OUT > 3 V (điển hình). Datasheet ghi "OFF-state diagnostic condition: Open Load, if VOUT > 3 V typ.; IN low". Không có điện trở kéo OUT lên Vbb thì OUT thả nổi và firmware không phát hiện được hở tải. Có thêm điện trở này không?
4. **Chân GND của BTS5210G** nối thẳng GND. Datasheet dùng R_GND 150 Ω để chịu đấu ngược nguồn. Chỉ là ghi chú phần cứng, firmware không bị ảnh hưởng.
5. **LED / nút trên board:** v2 không còn. Firmware sẽ dùng LED RGB và nút BOOT của DevKit. Có cần LED trạng thái riêng trên vỏ hộp không?
6. **J1 SMA không nối:** để dành cho LoRa ở ĐATN?
7. **Symbol `N8R2`** khác board thật N16R8. Không ảnh hưởng gán chân, chỉ cần sửa tên trong BOM.

## 6. Nguồn tra cứu

- [Infineon BTS5210G Data Sheet Rev 1.3 (2009-04)](https://www.infineon.com/dgdl/Infineon-BTS5210G-DS-v01_03-EN.pdf?fileId=5546d4625a888733015aa3feda34104e): ngưỡng IN, truth table, điều kiện phát hiện hở tải, độ trễ ST.
- [TI ADS1115 datasheet (SBAS444)](https://www.ti.com/lit/ds/symlink/ads1115.pdf): bảng địa chỉ theo ADDR, cấu hình conversion-ready, FSR, data rate.
- [Espressif ESP32-S3-DevKitC-1 v1.1 user guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html): các cách cấp nguồn loại trừ nhau, LED RGB ở GPIO38 (v1.1) hoặc GPIO48 (v1.0).

## 7. Rà soát theo file Altium (11/12/2026)

Mạch đã đặt (người dùng xác nhận 11/12); mục này ghi lại để dùng khi bring-up và viết báo cáo, không đề xuất sửa PCB. Nhãn: [VERIFIED] đọc từ file Altium hoặc datasheet; [INFERRED] suy luận, chưa đo hay mô phỏng.

| # | Phát hiện | Nhãn | Xử lý khi mạch về |
|---|---|---|---|
| 1 | **Tụ ngõ ra buck nhỏ hơn mạch mẫu.** Mạch nguồn theo ví dụ trong datasheet TPS54335A (SLVSCD5D, hình 22: EN 220 kΩ / 43,2 kΩ, RT 143 kΩ, L 15 µH, phần bù 3,74 kΩ + 12 nF + 120 pF) nhưng ra 3,3 V thay vì 5 V, và C10, C11 chỉ 4,7 µF (mẫu dùng 2 × 47 µF) mà giữ nguyên phần bù. R25 31,6 kΩ cho 3,33 V là đúng. | VERIFIED (giá trị), INFERRED (nguy cơ mất ổn định) | Hàn C10, C11 là 22 µF (cùng footprint 1206, ≥ 10 V, lưu ý mất dung lượng theo điện áp một chiều); đo gợn sóng 3V3 trước khi cắm DevKit |
| 2 | **+VOUT không có nguồn trên board.** Net +VOUT chỉ gồm CN3-1, D7, F3, R7, R14. CN4 (+VIN) chỉ nuôi buck. | VERIFIED | Cấp nguồn riêng vào CN3-1, hoặc nối ngoài CN4-1 sang CN3-1. Nếu +VOUT là 12 V, transmitter 4–20 mA còn khoảng 9,5 V sau D7 và shunt 100 Ω (2 V ở 20 mA) |
| 3 | **Dải +VIN.** Ngưỡng EN tăng 1,21 V (datasheet) với R17/R20 cho khởi động ≈ 7,6 V (tính theo công thức datasheet, có tính dòng Ip = 1,15 µA), cộng sụt D10 ≈ 0,4 V; tối đa 28 V (Recommended Operating Conditions). CN4 không có TVS. | VERIFIED (ngưỡng), tính tay (≈ 7,6 V) | Cấp ≥ 9 V; không cấp 5 V. Nguồn 24 V sát giới hạn 28 V |
| 4 | **R28 (10 kΩ kéo lên ADS_RDY) có trong Gerber.** PcbDoc được lưu lần cuối sau khi xuất Gerber 04/12, nhưng so bằng script (13/12): toàn bộ 254 pad và 501 đoạn đường đồng của PcbDoc đều có trong `01_Manufacture/Gerber` (vùng phủ đồng chưa so), kể cả hai pad của R28. Thư mục BOM, PickAndPlace còn trống. | VERIFIED (so file), UNKNOWN (zip này có đúng là bản đã gửi nhà máy) | Kiểm R28 khi hàn. `io_cfg.h` chưa bật pull-up nội cho GPIO21; nếu R28 không hàn thì bật pull-up nội (≈ 45 kΩ) |
| 5 | **ADS1115, dải đo.** Shunt 100 Ω: 20 mA = 2,0 V, 21 mA = 2,1 V, vượt ±2,048 V nên không phân biệt được mức quá dải NE43. | INFERRED | Cấu hình dải ±4,096 V trong driver M1 (đầu vào vẫn ≤ VDD + 0,3 V) |
| 6 | **CN1-3 (GND phía RS485) là net riêng**, chỉ nối CM1-5, không nối GND board (CM1-4). | VERIFIED | Đo thông mạch trên module thật xem hai chân GND có nối nhau bên trong không |
| 7 | Đã xác nhận từ netlist: không có điện trở kéo OUT lên Vbb (câu 3 mục 5), GND của BTS5210G nối thẳng, chân 5V0 của DevKit để trống và +3V3 vào chân 3V3 (câu 1), J1 SMA không nối net nào. | VERIFIED | Như mục 5 |
| 8 | **Đường OUTPUT1/OUTPUT2 chỉ rộng 0,381 mm** (đồng 1 oz, dài ≈ 13 mm); Vbb sau F3 rộng 0,6 mm. Theo công thức gần đúng IPC-2221, khoảng 1,2 A ở mức tăng 10 °C, thấp hơn I_L(NOM) 1,8–2,4 A của BTS5210G và cầu chì 3 A. | VERIFIED (bề rộng), INFERRED (khả năng chịu dòng) | Thử tải DO ≤ 1 A/kênh, đo nhiệt trước khi tăng |
| 9 | Số liệu board: 152,25 × 72,00 mm, 2 lớp, 1 oz, lõi FR-4 1,5 mm, HASL, 4 lỗ Ø4,0 mm dạng khoét viền, clearance chung 0,2 mm, via Ø0,6 / 0,3 mm, 70 via, mọi linh kiện ở mặt trên. Chi tiết: `70_VIET_BAO_CAO/chatgpt/PCB_V2_SO_LIEU.md` | VERIFIED trên file | DRC / ERC chưa chạy |
