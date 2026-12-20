# Hướng dẫn cắm và thử hai DevKit (10/12/2026)

Mục tiêu: S3 số 1 (**node**) đọc ES35-SW qua RS485, gửi ESP-NOW; S3 số 2 (**gateway**) nhận rồi đẩy MQTT lên Mosquitto trên laptop → Node-RED.

Trạng thái: firmware build OK, **chưa nạp, chưa chạy lần nào**. Mọi bước dưới đây là lần thử đầu tiên; gặp lỗi là chuyện bình thường, ghi lại log gửi mình.

Các giá trị cần thay: `<SSID>`, `<PASS>` (Wi-Fi 2.4 GHz của router; ESP32-S3 **không** có 5 GHz, mạng `P617_5G` hiện tại của laptop có thể chỉ là băng 5 GHz, hãy chọn SSID 2.4 GHz của cùng router), `<IP_LAPTOP>` (lúc soạn: 192.168.1.24 trên cổng Ethernet; kiểm lại bằng `ipconfig`).

## 0. Đấu dây

Chỉ cần ghép cảm biến vào **node**. Gateway để trơ (không cần cảm biến).

| Từ | Tới | Ghi chú |
|---|---|---|
| ES35-SW nguồn (+) / (−) | nguồn ngoài 12 V (8–30 V) | **không** lấy từ chân 3V3/5V của DevKit |
| ES35-SW A / B | A / B của module TTL-RS485 | |
| Module TTL-RS485 VCC | 3V3 của DevKit | cấp 3V3 để chân RXD của module ra mức 3,3 V, an toàn cho GPIO |
| Module GND | GND DevKit **và** (−) nguồn 12 V | nối chung mass cả ba |
| DevKit GPIO13 (RS485_TX) | chân nhận dữ liệu của module (RXD / DI) | |
| DevKit GPIO14 (RS485_RX) | chân phát dữ liệu của module (TXD / RO) | |

Nhãn TX/RX trên module hay gây nhầm: nếu `mb read` báo hết thời gian (timeout) mà nguồn, A/B đều đúng, **đổi chéo hai dây GPIO13 / GPIO14** rồi thử lại. Nếu đọc được nhưng toàn byte rác, đảo A/B.

## 1. Nạp firmware (mỗi lần một board)

1. Cắm **một** board vào cổng UART (cổng CH343), báo mình; mình dò COM và nạp. Hoặc tự chạy, thay `COMx`:

```powershell
cd C:\Users\Admin\Documents\Me\TotNghiepThoi\60_FIRMWARE\fioc-esp32s3
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/idf.ps1 -p COMx flash
```

2. Nạp xong, rút ra, dán nhãn **NODE** hoặc **GATEWAY** lên board rồi mới cắm board kia (để khỏi lẫn).
3. Mở console: chạy `monitor` trong terminal riêng của bạn (cần cửa sổ tương tác, thoát bằng Ctrl+]):

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/idf.ps1 -p COMx monitor
```

Kỳ vọng khi boot: dòng `[vai trò] gateway` (mặc định), prompt console, cảnh báo "Wi-Fi chưa bật" vì chưa có SSID.

## 2. Lấy MAC của hai board

Trên mỗi board gõ `espnow`, ghi lại dòng `MAC của mình : AA:BB:...`. (MAC đọc được kể cả khi chưa cấu hình Wi-Fi.)

## 3. Cấu hình

**GATEWAY:**
```
wifi set "<SSID>" "<PASS>"
mqtt set mqtt://<IP_LAPTOP>:1883
role gateway
espnow peer <MAC của NODE>
reboot
```

**NODE** (cũng phải nối đúng cùng Wi-Fi: để hai con cùng kênh thì ESP-NOW mới thông):
```
wifi set "<SSID>" "<PASS>"
role node
node name node01
espnow peer <MAC của GATEWAY>
reboot
```

Mỗi lệnh `set` chỉ lưu vào NVS, có hiệu lực sau `reboot`. Gõ `wifi`, `mqtt`, `espnow`, `node`, `role` không tham số để xem lại.

## 4. Chạy broker trên laptop

Dịch vụ Mosquitto của Windows chỉ nghe localhost nên phải thay bằng bản nghe cả LAN. Mở PowerShell **Run as administrator**:

```powershell
Stop-Service mosquitto
& "C:\Program Files\mosquitto\mosquitto.exe" -c "$env:USERPROFILE\mosquitto\fioc.conf" -v
```

Để cửa sổ này mở (nó in log từng kết nối). Windows Firewall đã có luật cho mosquitto; mạng đang đặt `Public` và luật cũng áp cho Public nên chắc ổn. Nếu board không nối được, kiểm bước này đầu tiên.

Mở một cửa sổ khác để xem mọi bản tin:

```powershell
& "C:\Program Files\mosquitto\mosquitto_sub.exe" -h 127.0.0.1 -t "fioc/#" -v
```

## 5. Thử theo từng bước (dừng ở bước nào hỏng, đừng nhảy tiếp)

| Bước | Làm | Kỳ vọng | Nếu không |
|---|---|---|---|
| A. Board sống | `info`, `tasks`, `di`, `do 1 on` rồi `do 1 off` (chưa nối tải) | in được phiên bản, heap; đọc DI/DO | gửi mình log boot |
| B. Wi-Fi + MQTT (gateway) | sau reboot, xem log | `đã nối broker`; `wifi` báo có IP; `mosquitto_sub` thấy `fioc/dev01/status online ...` rồi `fioc/dev01/data` mỗi 1 s | `wifi` báo chưa nối: sai SSID/PASS hoặc mạng 5 GHz. Có IP mà không nối broker: chưa dừng dịch vụ mosquitto cũ, sai `<IP_LAPTOP>`, hoặc tường lửa |
| C. Cảm biến (trên NODE) | `mb read 1 3 0 2` | `nhận 9 byte: 01 03 04 xx xx xx xx crc crc`, kết quả OK, thanh ghi 0 = nhiệt độ ×10, thanh ghi 1 = độ ẩm ×10 (ví dụ 253 = 25,3 °C) | timeout: kiểm nguồn 12 V, mass chung, A/B, đổi chéo TX/RX (mục 0). Ghi lại byte nhận để mình đối chiếu bảng thanh ghi, vì bảng này chưa kiểm với manual |
| D. Node đọc cảm biến | `node` | `lần đọc gần nhất ... OK`, có nhiệt độ / độ ẩm hợp lý | `node mbid <n>` nếu cảm biến không phải ID 1 |
| E. ESP-NOW | trên NODE gõ `espnow`; trên GATEWAY gõ `espnow` | NODE: `gửi ACK` tăng mỗi 2 s. GATEWAY: `nhận đúng` tăng | `gửi lỗi` tăng: sai MAC peer hoặc hai board khác kênh Wi-Fi. `MAC lạ` tăng: gateway chưa đặt đúng `espnow peer` |
| F. Lên MQTT | `mosquitto_sub` | có `fioc/node01/data` (temp, hum), `fioc/node01/status online`. Rút nguồn node thì sau 10 s gateway báo `fioc/node01/status offline` và `data` có `st:"STALE"`, giá trị null. Rút riêng cảm biến thì sau 3 lần đọc lỗi (khoảng 6 s) gói mang `COMM_ERROR` | |
| G. Dashboard | bật Node-RED (hiện chưa chạy), **tắt tab fake-device**; mở http://localhost:1880/dashboard | số liệu thật | |
| H. Lệnh DO | từ dashboard hoặc `mosquitto_pub` gửi `{"id":"t1","op":"do_set","ch":1,"on":true}` tới `fioc/dev01/cmd` | `fioc/dev01/ack` đúng id; DO1 đổi | không nối tải thật |

Nếu chỉ có **một** board lúc này: đặt `role standalone`, nối cảm biến, reboot; board vừa đọc cảm biến vừa tự đẩy MQTT, không cần ESP-NOW. Bước B, C, D, F làm được hết.

## 6. Gửi lại cho mình khi lỗi

Dán: log boot (từ dòng `[vai trò]` trở đi), kết quả các lệnh `wifi`, `mqtt`, `espnow`, `node`, `mb read ...`, và vài dòng cuối của cửa sổ `mosquitto -v`.
