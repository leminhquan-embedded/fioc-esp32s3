# Web app dashboard FIOC (tự viết)

Một trang web duy nhất (`index.html`, không thư viện ngoài) đọc dữ liệu thật từ Mosquitto và hiển thị giống dashboard Node-RED: trạng thái thiết bị, hai đồng hồ AI, đồ thị, đèn DI/DO, công tắc điều khiển DO có chờ `ack`, nhật ký sự kiện. Viết 08/12/2026.

## 1. Nó làm việc thế nào

```text
 firmware (hoặc thiết bị giả) ──MQTT 1883──► Mosquitto ◄──WebSocket 9001── trình duyệt (index.html)
```

- Trình duyệt không nói được MQTT qua TCP thuần, nên Mosquitto mở thêm một cổng **WebSocket** (9001, chỉ nghe localhost). Trang web nói MQTT 3.1.1 qua WebSocket.
- Giao thức MQTT (CONNECT, SUBSCRIBE, PUBLISH QoS 0/1, nhận retained, PINGREQ) do mình viết tối thiểu ngay trong `index.html`, mục "1. MQTT 3.1.1 qua WebSocket", khoảng 60 dòng. Không dùng thư viện nào, nên đọc là hiểu thư MQTT gồm những byte gì.
- Mọi hiểu biết về JSON của `data` nằm trong hàm `parseData()` (mục 2 của file). Định dạng `data` là **đề xuất chưa chốt** (mỗi điểm `v`, `st`, `seq`, `t`, `tv`, theo `ARCHITECTURE.md` mục 7.5). Đổi định dạng thì chỉ sửa hàm đó.

## 2. Chạy

1. Mosquitto phải chạy với cấu hình có cổng WebSocket (`%USERPROFILE%\mosquitto\fioc.conf`):

```text
allow_anonymous true

listener 1883
protocol mqtt

listener 9001 127.0.0.1
protocol websockets
```

   Nếu dịch vụ Windows `mosquitto` mặc định đang giữ cổng 1883, dừng nó trước (PowerShell **admin**, xem `docs/DASHBOARD_SETUP.md` mục 2), rồi chạy:

```powershell
& "C:\Program Files\mosquitto\mosquitto.exe" -c "$env:USERPROFILE\mosquitto\fioc.conf" -v
```

2. Chạy máy chủ tĩnh (chỉ cần Node.js, không cài gì thêm):

```powershell
cd 60_FIRMWARE\fioc-esp32s3\tools\dashboard\web
node serve.js
```

3. Mở <http://localhost:8080>. Thanh trên cùng có ô địa chỉ broker (mặc định `ws://localhost:9001`) và mã thiết bị (mặc định `dev01`); có thể đặt qua URL: `http://localhost:8080/?dev=dev02`.

Dùng với board thật: board publish `fioc/<mã thiết bị>/data|status|event` và nghe `cmd`, y như dashboard Node-RED (xem `docs/DASHBOARD_SETUP.md` mục 6). Web app không phân biệt thiết bị giả hay thật.

## 3. Đã chạy thử và chưa chạy thử (08/12/2026)

**Đã chạy thử trên máy này** (Mosquitto 2.1.4, Edge, thiết bị giả trong Node-RED và `mosquitto_pub`):

- Kết nối WebSocket, subscribe, nhận `data`/`status`/`event`/`ack` (kể cả `status` retained).
- Đồng hồ, đồ thị 5 phút, DI/DO, tuổi dữ liệu và `seq` cập nhật theo bản tin.
- Gạt công tắc DO1: publish `cmd` QoS 1, thiết bị giả trả `ack` `ok`, DO1 đổi trong `data`, nhật ký ghi sự kiện.
- Thiết bị thử `devtest` (gửi bằng `mosquitto_pub`, giống kiểu firmware sẽ gửi): AI `NOT_READY` hiện xám (không đỏ); dừng gửi thì tuổi dữ liệu tăng và đỏ "quá hạn"; `status = offline` hiện `OFFLINE`; lệnh không ai trả lời hiện "không có ack sau 5 s".

**Chưa chạy thử:**

- Board thật (firmware chưa có MQTT ở thời điểm viết).
- Mở từ máy khác trong LAN (cổng 9001 đang bind `127.0.0.1`, `serve.js` cũng chỉ nghe localhost).
- Tự kết nối lại khi broker khởi động lại (code có, chưa thử); lỗi mạng giữa chừng; nhiều thiết bị cùng lúc; điện thoại.
- Mật khẩu cho broker (web app chưa có ô nhập user/mật khẩu).
- Chỉ thử trên Edge/Chromium.

## 4. So với ThingsBoard

Đây là dashboard **một thiết bị, một trang, không lưu lịch sử**: đồ thị chỉ có 5 phút kể từ lúc mở trang (đóng trang là mất). Không có tài khoản người dùng, quản lý nhiều thiết bị, cảnh báo gửi đi, trình kéo-thả widget. Đủ cho mục tiêu "thấy được trạng thái và điều khiển được thiết bị của đồ án", không thay thế một nền tảng IoT. Xem `tools/dashboard/SO_SANH_NODERED_THINGSBOARD.md`.

Các ngưỡng hiển thị (5 s quá hạn, 5 s chờ `ack`, đồ thị 5 phút, màu đồng hồ đổi tại 4 và 20 mA) là lựa chọn của dashboard [ASSUMPTION], nằm ở đầu mục 3 của `index.html`.
