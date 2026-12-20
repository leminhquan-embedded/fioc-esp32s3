# Kế hoạch tạm: 2 con S3, node đọc ES35-SW → ESP-NOW → gateway → MQTT

Trạng thái: **kế hoạch 09/12/2026, người dùng đã duyệt (09/12). Đã code và build OK; CHƯA nạp lên DevKit, CHƯA thử với cảm biến thật, CHƯA thử ESP-NOW giữa hai con.**

**Khác với bản kế hoạch ban đầu (đã làm theo thực tế):**
- Bảng thanh ghi ES35-SW lấy từ bài hướng dẫn kết nối PLC Mitsubishi FX5U của EPCB (xem mục 2), vì manual PDF bị khóa mật khẩu. Code đọc function 03, địa chỉ 0 = nhiệt độ, địa chỉ 1 = độ ẩm, đều x10. **Chưa đối chiếu với manual của hãng, chưa thử trên cảm biến.**
- Gói ESP-NOW dùng `temp_x10` / `hum_x10` (số x10 đúng như cảm biến trả), không phải x100 như dự kiến ở mục 4.
- Thêm vai trò `standalone` (mục 3), lệnh console `role`, `node`, `espnow`, `mb read`.
- Logic Modbus nằm ở `libraries/modbus_rtu` (CRC16, dựng yêu cầu, kiểm phản hồi), **đã chạy test trên PC**: khung mẫu `01 03 00 00 00 02 C4 0B`, phản hồi đúng, sai CRC / ID / độ dài, exception. Phần nối với UART (`app/app_modbus.c`) chưa thử.

## 1. Mô hình và lý do

```text
 [ES35-SW] --RS485--> [S3 số 1 "node"] --ESP-NOW--> [S3 số 2 "gateway"] --Wi-Fi/MQTT--> [Mosquitto] -> [Node-RED] -> [ThingsBoard]
   8-30 V             Modbus RTU master            nhận gói, đẩy lên broker                laptop         đường A          (người dùng làm, ChatGPT hướng dẫn)
```

- Đây là **cầu tạm** trong lúc chờ mạch in (người dùng báo 09/12). Cùng một firmware nạp cho cả hai con; vai trò (`node` / `gateway`) lưu NVS bằng lệnh console, đổi cần `reboot`.
- **Ngoài brief ĐA2 [VERIFIED so với `ARCHITECTURE.md`]:** bước ESP-NOW giữa hai S3 và khái niệm "vai trò" không có trong brief. Phần **đọc ES35-SW qua Modbus RTU** thì nằm trong phạm vi (M4, `ARCHITECTURE.md` mục 7.4) và dùng lại được trên board v2. Chưa có quyết định nào được GVHD duyệt, nên không ghi ESP-NOW như một tính năng của sản phẩm trong báo cáo, chỉ như phương tiện thử nghiệm.

## 2. Cảm biến ES35-SW (những gì đã biết)

Nguồn: [trang sản phẩm EPCB](https://epcb.vn/products/cam-bien-nhiet-do-do-am-rs485-modbus-rtu-es35-sw), [bài blog EPCB](https://sites.google.com/view/epcbvn/blog/gi%C3%A1m-s%C3%A1t-nhi%E1%BB%87t-%C4%91%E1%BB%99-%C4%91%E1%BB%99-%E1%BA%A9m-v%E1%BB%9Bi-c%E1%BA%A3m-bi%E1%BA%BFn-es35-sw) (đọc qua công cụ tóm tắt, chưa đối chiếu manual).

| Mục | Giá trị | Nhãn |
|---|---|---|
| Giao tiếp | RS485 Modbus RTU; chip SHT35 | [VERIFIED trên trang EPCB] |
| Nguồn | 8–30 VDC. Dây: đỏ VCC, đen GND, vàng A+, xanh dương B- (blog cũ ghi GND màu nâu: kiểm trên dây thật) | [VERIFIED một phần] |
| Địa chỉ | DIP 1–4 đều OFF thì đặt bằng phần mềm; có ON thì theo công tắc. DIP 5 ON = điện trở đầu cuối | [VERIFIED trang EPCB] |
| Mặc định | ID 1, 9600, không parity, 1 stop (blog ghi "data bits 1", nhiều khả năng là 8) | [VERIFIED blog; data bits = INFERRED] |
| Bảng thanh ghi, hệ số nhân, function code | Function 03, địa chỉ 0 = nhiệt độ, địa chỉ 1 = độ ẩm, đều x10; mặc định ID 1, 9600, 8N1, không parity, 1 stop. Nguồn: [bài PLC Mitsubishi FX5U của EPCB](https://epcb.vn/blogs/news/plc-mitsubishi-fx-5u-5uj-ket-noi-cam-bien-rs485-modbus-rtu-es35-sw) (đọc qua công cụ tóm tắt) | [VERIFIED một phần: chưa đối chiếu manual] |
| Nhiệt độ có dấu không | Chưa biết; code coi là int16 | [ASSUMPTION] |

Không đoán thanh ghi. Người dùng cung cấp manual (có link Google Drive / MediaFire trên trang EPCB), hoặc dùng lệnh `mb read` (mục 3) để dò.

## 3. Việc cho từng con

**Vai trò (người dùng yêu cầu 09/12: mỗi con cấu hình làm việc khác nhau, vì cả hai sẽ gắn lên mạch in):** khóa NVS `role`, lệnh `role [node|gateway|standalone]`, đổi cần `reboot`. Mỗi con tự chọn độc lập, không hard-code theo con nào.

| `role` | Đọc ES35-SW (RS485) | ESP-NOW | MQTT lên broker |
|---|---|---|---|
| `gateway` (mặc định, như firmware hiện tại) | không | nhận | có: `fioc/<dev_id>/...` và `fioc/<node_id>/...` thay cho node |
| `node` | có | gửi | không |
| `standalone` | có | không | có: tự đẩy `fioc/<node_id>/...`, không cần con thứ hai |

`standalone` là một dòng thêm vào bảng, gần như không tốn code (node ghi thẳng vào chỗ gateway nhận gói), và cho phép một con đứng một mình lên ThingsBoard nếu con kia hỏng hoặc chưa có.

**Dùng chung (cả hai):** `app_cfg` thêm khóa `role` (mặc định `gateway`, vì firmware hiện tại đã chạy như gateway). `app_wifi` cả hai con nối **cùng một AP**, nhờ đó cùng kênh Wi-Fi, điều kiện để ESP-NOW chạy khi con nhận đang giữ kết nối Wi-Fi [INFERRED từ tài liệu Espressif, chưa thử]. Tên mới: `app/app_espnow.c/.h` (gửi / nhận gói, lọc MAC).

**Node (S3 số 1):**
- `libraries/modbus_rtu.c/.h`: CRC16, dựng yêu cầu function 03/04, kiểm phản hồi. Không include header ESP-IDF (đúng quy tắc tầng `libraries/`, test được trên PC). Tự viết khoảng 80 dòng thay vì `esp-modbus` (D-FW10 còn là "đề xuất"; lý do: bạn muốn hiểu code, và một yêu cầu đọc đơn giản không cần cả thư viện). Có thể đổi sang `esp-modbus` ở M4.
- Dùng lại `drivers/rs485` (UART1, GPIO14 TX / GPIO13 RX, 9600 8N1; đảo ngày 18/12, xem `PINMAP_V2.md`): **cùng chân với board v2**, nên code sang board thật không đổi.
- Lệnh console `mb read <id> <fn> <addr> <số thanh ghi>`: in byte thô và giá trị đã giải mã CRC. Dùng để dò thanh ghi và kiểm sau này.
- `app/task_node.c`: mỗi 2 s hỏi cảm biến; gửi một gói ESP-NOW. Lỗi (timeout, sai CRC, exception) liên tiếp 3 lần thì gói mang `status = COMM_ERROR`. Node **không bật MQTT** (nên không trùng `dev_id` với gateway).

**Gateway (S3 số 2):**
- Nhận gói trong callback ESP-NOW, bỏ vào hàng đợi tĩnh; `task_cloud` lấy ra (hàng đợi hiện chỉ chứa `cmd`, sẽ đổi thành phần tử có nhãn loại).
- Publish `fioc/<node_id>/data` (QoS 0, mỗi khi có gói mới) và `fioc/<node_id>/status` (retained). Mỗi điểm đúng dạng `{v, st, seq, t, tv}`: `TEMP` (°C), `HUM` (%RH), và từ gói v2 (18/12) thêm `AI1`, `AI2` (mA, 4-20 mA của node; `st` theo từng kênh, độc lập với Modbus). `<node_id>` mặc định `node01`, cấu hình được ở node.
- **Quá 10 s không có gói thì `st = "STALE"`** và gửi event; không giữ giá trị cũ như còn mới. `seq` lấy từ node, nên mất gói thấy ngay ở khoảng trống `seq`.
- Gateway vẫn gửi `fioc/dev01/...` như cũ (DI/DO/AI NOT_READY), không đổi.

## 4. Gói ESP-NOW (ĐỀ XUẤT)

| Trường | Kiểu | Ghi chú |
|---|---|---|
| `magic` / `ver` | u16 `0xF10C` / u8 `2` | Bỏ gói lạ. v2 (18/12): thêm AI |
| `node_id` | char[8] | `node01` |
| `seq` | u32 | Tăng mỗi lần hỏi cảm biến, kể cả khi lỗi |
| `t_ms` | u32 | ms từ lúc node boot (chưa có SNTP) |
| `temp_x100`, `hum_x100` | i16, u16 | Chỉ có nghĩa khi `st = OK`. Hệ số tùy bảng thanh ghi |
| `st` | u8 | `OK` / `COMM_ERROR` (chỉ nói về ES35 qua Modbus) |
| `ai_st[2]` | u8 | v2: `fio_status_t` của AI1, AI2 trên node |
| `ai_has_v` | u8 | v2: bit i = 1 thì `ai_ua[i]` có số |
| `ai_ua[2]` | i32 | v2: µA (12447 = 12,447 mA) |
| `crc16` | u16 | Kiểm toàn gói |

Gateway chỉ nhận gói từ **một MAC đã đặt** (`espnow peer <mac>`), vì ESP-NOW không mã hóa theo mặc định; ai trong vùng phủ sóng cũng gửi giả được nếu không lọc. Bật mã hóa PMK/LMK là bước sau, chưa làm.

## 5. Kiểm thử và mức "đã kiểm chứng" (mỗi bước độc lập)

1. Build OK: kiểm được ngay.
2. Node: `mb read` ra đúng byte từ cảm biến thật (cần module RS485 và nguồn 8–30 V). So nhiệt độ với nhiệt kế / app Insight Sensor của EPCB.
3. Node → gateway: gateway in gói nhận được ra console; rút nguồn node thì `STALE` sau 10 s.
4. Gateway → broker: `mosquitto_sub -t "fioc/#" -v` thấy `fioc/node01/data`.
5. Broker → ThingsBoard: người dùng làm, tôi không đụng (session `thingsboard-fioc` và hướng dẫn ChatGPT).

Bước 2 và 3 cần phần cứng thật; không ghi "đã chạy" trước khi thấy kết quả.

Kết quả 18–19/12/2026: bước 2, 3 và 4 **đạt** trên 2 board v2, kể cả phép thử STALE (19/12) và chạy liên tục ~15 h 38 min không reset, không mất kết nối (19/12). Lỗi gặp và cách sửa ở `docs/BRINGUP_V2.md` mục "Kết quả".

## 6. Cần bạn cung cấp

1. **Bảng thanh ghi ES35-SW** (địa chỉ thanh ghi nhiệt độ / độ ẩm, function code, hệ số nhân, có dấu hay không). Người dùng đưa `ES35-SW-USER-MANUAL-VI.pdf` (09/12) nhưng **file bị khóa mật khẩu, không đọc được**; cần bản không khóa hoặc dán bảng thanh ghi vào chat. Không bẻ khóa file.
2. Xác nhận ID và baud thật của cảm biến (nếu đã đổi bằng phần mềm EPCB).
3. Hai DevKit: cổng COM từng con. Con nào làm node (gắn module RS485), con nào làm gateway.

## 7. Rủi ro

- **Module RS485 tự đổi chiều chưa đo thời gian chuyển [UNKNOWN]** (mục 7.4, 11): có thể mất byte đầu phản hồi ở baud cao; 9600 thường ổn, kiểm bằng `mb read`.
- ESP-NOW và Wi-Fi dùng chung radio: lúc Wi-Fi mất, kênh có thể lệch, gói rơi. Kiểm khi thử bước 3.
- Chưa có failsafe và khóa lỗi DO (M2): giữ nguyên cảnh báo, không nối tải thật.
