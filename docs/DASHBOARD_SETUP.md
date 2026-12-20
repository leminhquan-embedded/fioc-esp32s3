# Mosquitto + Node-RED: dashboard FIOC

Trạng thái (cập nhật 07/12/2026): **dashboard đã chạy thử trên máy này với thiết bị giả**. **Chưa chạy với board thật, chưa thử từ máy khác trong mạng LAN.** Mục 0 liệt kê bước nào đã chạy, bước nào chưa. Các chỗ chưa kiểm được ghi `[UNKNOWN]`.

## 0. Đã chạy thử và chưa chạy thử

Phiên bản thật đã cài trên laptop (07/12/2026, Windows 11, PowerShell/Git Bash):

| Phần mềm | Phiên bản | Cách cài |
|---|---|---|
| Mosquitto | 2.1.4 (Windows x64) | Installer `mosquitto-2.1.4-install-windows-x64.exe` (27 MB) từ mosquitto.org, chạy `/S` với quyền admin. Installer **không có chữ ký số** |
| Node.js | v24.19.0 (có sẵn) | Không cài mới |
| Node-RED | 5.0.10 (yêu cầu Node >= 22.9) | `npm install -g node-red@5.0.10` |
| Dashboard 2.0 | `@flowfuse/node-red-dashboard` 1.38.0 | `npm install @flowfuse/node-red-dashboard@1.38.0` trong `%USERPROFILE%\.node-red` |

**Đã chạy thử trên máy (CHẠY ĐƯỢC, chưa phải kiểm chứng trên phần cứng):**

- Node-RED 5.0.10 khởi động và chạy bình thường trên Node 24.19.0.
- Mosquitto với `listener 1883` + `allow_anonymous true` (file `%USERPROFILE%\mosquitto\fioc.conf`) mở cổng 1883 trên mọi địa chỉ (`0.0.0.0`).
- Nạp flow `tools/dashboard/fioc_dashboard_flow.json` (43 node) vào Node-RED, deploy không lỗi, dashboard mở được ở `http://localhost:1880/dashboard`. **Cách nạp lúc thử là gửi qua Admin API của Node-RED** (`POST /flows`), chưa thử menu ☰ → Import trong editor (cùng một file JSON).
- Với thiết bị giả: 2 đồng hồ AI1/AI2 nhảy theo bản tin 1 giây; đồ thị hai đường; DI/DO đổi theo bản tin; tuổi dữ liệu và `seq` cập nhật.
- AI2 giả "đứt dây" (10 giây cuối mỗi phút): đồng hồ AI2 đổi sang đỏ, hiện chip `⚠ OPEN_WIRE — Đứt dây`, nhật ký sự kiện ghi "lỗi xuất hiện / hết lỗi".
- Điều khiển DO: gạt công tắc DO2 trên giao diện, thiết bị giả nhận `cmd`, trả `ack` kết quả `ok`, DO2 đổi sang ON trong `data`, nhật ký ghi "DO2 đổi lệnh ON (nguồn: cmd, id …)". Lệnh gửi từ ngoài bằng `mosquitto_pub` (DO1) cũng được xử lý. Lệnh sai (`ch=3`, nút inject "gửi lệnh sai") nhận `ack` `rejected` kèm lý do.
- Tắt tab thiết bị giả: tuổi dữ liệu tăng (đã thấy 10 s, 17 s) và chuyển đỏ "quá hạn", `seq` đứng yên.
- Gửi `status = offline` (retained) bằng `mosquitto_pub`: ô trạng thái đổi sang `OFFLINE`. Đây là gửi tay, **chưa phải LWT thật** (LWT là việc của broker khi thiết bị mất kết nối, cần board hoặc client có cấu hình will).
- Ảnh chụp dashboard (Edge headless): `70_VIET_BAO_CAO/figures/dashboard_tong_quan.png`, `dashboard_canh_bao_dut_day.png`.

**CHƯA chạy thử:**

- Board thật (firmware ĐA2 chưa có `task_cloud`; dạng JSON của `data`, `status`, `event` là đề xuất, xem mục 7).
- Kết nối từ máy khác trong LAN tới Mosquitto (tường lửa, mạng Public/Private). Installer có tạo rule tường lửa "mosquitto" Inbound cho profile **Public** (liệt kê được bằng `Get-NetFirewallRule`), nhưng chưa thử từ ESP32 hay máy khác. Mạng Wi-Fi hiện tại của laptop đang được Windows xếp loại **Public**.
- Xem dashboard từ máy khác: log Node-RED ghi `Server now running at http://127.0.0.1:1880/`, tức Node-RED 5.0.10 **chỉ nghe localhost** theo mặc định. Muốn máy khác mở được thì phải đặt `uiHost` trong `settings.js` [UNKNOWN: chưa thử].
- LWT thật, mật khẩu cho broker (mục 8), chuyển đường Ethernet ↔ Wi-Fi, giao diện điện thoại / chế độ tối.
- Thông số thời gian của dashboard (5 s quá hạn, 5 s chờ ack, dải đổi màu đồng hồ tại 4 và 20 mA, đồ thị giữ 5 phút) là lựa chọn hiển thị của mình [ASSUMPTION], không phải yêu cầu của firmware.

**Hai dashboard dùng chung một broker và một định dạng bản tin:** dashboard Node-RED (tài liệu này) và web app tự viết `tools/dashboard/web/` (một file HTML, đọc Mosquitto qua WebSocket, xem `tools/dashboard/web/README.md`). Cả hai đã chạy thử với thiết bị giả; chưa cái nào chạy với board thật. Điểm `st = NOT_READY` (ví dụ AI trước khi có ADS1115 ở M1) hiển thị trung tính (xám), không phải lỗi đỏ: đã làm ở web app và đã nạp vào flow Node-RED ngày 08/12 nhưng **chưa quan sát bằng mắt trên Node-RED** (chỉ web app đã thử).

## 1. Mục tiêu và bức tranh tổng thể

```text
 [ESP32-S3 fioc]  --- Ethernet (khi cắm cáp) hoặc Wi-Fi (khi không cắm cáp) ---+
                                                                                v
                                                                         [Router / AP]
                                                                                |
                                                          +---------------------+
                                                          v
                                               [Laptop của bạn]
                                                 ① Mosquitto  (broker, cổng 1883)
                                                 ② Node-RED   (cổng 1880)
                                                      └─ dashboard: http://localhost:1880/dashboard
```

- **Broker** (Mosquitto) là "bưu điện": thiết bị gửi thư (publish) vào một nhãn (topic), ai đăng ký nhãn đó (subscribe) thì nhận được. Broker không hiểu nội dung thư.
- **Node-RED** là công cụ kéo-thả: nhận thư từ broker, xử lý, vẽ lên trang web (dashboard).
- Cả hai chạy trên **laptop**, không chạy trên ESP32. Việc của ESP32 chỉ là publish đúng topic, đúng định dạng.

Mục 2 → 5 chạy được **không cần board** (thiết bị giả nằm ngay trong Node-RED). Mục 7 là chỗ chuyển sang board thật.

## 2. Mở lại dashboard (máy này đã cài xong)

Mở **hai cửa sổ PowerShell** và để mở suốt lúc dùng.

Cửa sổ 1, Mosquitto (thấy log từng thư):

```powershell
& "C:\Program Files\mosquitto\mosquitto.exe" -c "$env:USERPROFILE\mosquitto\fioc.conf" -v
```

Cửa sổ 2, Node-RED:

```powershell
node-red
```

Rồi mở <http://localhost:1880/dashboard>. Flow nằm trong `%USERPROFILE%\.node-red\flows.json` nên lần sau tự nạp, không phải import lại. Editor để sửa flow: <http://localhost:1880>.

Lưu ý về dịch vụ Windows: installer đã đăng ký dịch vụ `mosquitto` kiểu **Automatic** với cấu hình mặc định (chỉ nghe localhost). Ngày 07/12 mình đã dừng dịch vụ này để chạy bản có cấu hình LAN ở trên. Sau khi khởi động lại máy, dịch vụ có thể tự chạy lại và chiếm cổng 1883 [INFERRED]; khi đó `mosquitto.exe` ở cửa sổ 1 báo cổng đang bị dùng. Cách xử lý (PowerShell **Run as administrator**):

```powershell
Stop-Service mosquitto
Set-Service mosquitto -StartupType Manual
```

## 3. Cài từ đầu trên máy khác (các bước này đã làm đúng như vậy ngày 07/12)

1. **Mosquitto:** tải bản Windows 64-bit từ <https://mosquitto.org/download/> (`mosquitto-2.1.4-install-windows-x64.exe`), chạy installer mặc định, vào `C:\Program Files\mosquitto`. Installer không tự thêm vào `PATH`, nên các lệnh dùng đường dẫn đầy đủ.
2. Mosquitto 2.x **chỉ nhận kết nối từ chính máy đó** nếu không có file cấu hình. Tạo file cấu hình riêng (không cần admin):

```powershell
New-Item -ItemType Directory -Force "$env:USERPROFILE\mosquitto" | Out-Null
@"
allow_anonymous true

listener 1883
protocol mqtt

listener 9001 127.0.0.1
protocol websockets
"@ | Set-Content -Encoding ascii "$env:USERPROFILE\mosquitto\fioc.conf"
```

Cổng 9001 (WebSocket, chỉ localhost) chỉ cần cho web app tự viết ở `tools/dashboard/web/` (xem `tools/dashboard/web/README.md`); Node-RED và board dùng cổng 1883. Cấu hình này đã chạy thử ngày 08/12/2026 (Mosquitto báo mở cổng 1883 và 9001).

> `allow_anonymous true` nghĩa là ai trong cùng mạng cũng publish được, không cần mật khẩu. Chấp nhận được khi thử trong nhà / phòng lab. Trước buổi demo ở nơi đông người nên thêm mật khẩu (mục 8). Firmware đã dự kiến khóa `mqtt_user` / `mqtt_pass` trong NVS (`ARCHITECTURE.md` mục 7.6).

3. Dừng dịch vụ mặc định nếu đang chạy (xem mục 2), rồi chạy broker bằng lệnh ở mục 2.
4. **Node-RED** (Node.js >= 22.9; máy này dùng v24.19.0), PowerShell không cần admin:

```powershell
npm install -g node-red@5.0.10
node-red
```

5. **Thư viện dashboard** (gói mới `@flowfuse/node-red-dashboard`, **không** phải gói cũ `node-red-dashboard`). Dừng Node-RED rồi:

```powershell
cd $env:USERPROFILE\.node-red
npm install @flowfuse/node-red-dashboard@1.38.0
```

   Hoặc trong editor: ☰ → Manage palette → Install.
6. **Nạp flow:** ☰ → Import → chọn `tools/dashboard/fioc_dashboard_flow.json` → Import → Deploy. Mở <http://localhost:1880/dashboard>.

Mở tường lửa cho thiết bị khác (PowerShell **admin**, một lần; chưa thử trên máy này, xem mục 0):

```powershell
New-NetFirewallRule -DisplayName "Mosquitto MQTT 1883" -Direction Inbound -Protocol TCP -LocalPort 1883 -Action Allow -Profile Private
```

Quy tắc này chỉ áp dụng cho mạng loại **Private**. Nếu Windows xếp mạng Wi-Fi là **Public** (máy này đang vậy) thì thêm `Public` vào `-Profile` hoặc đổi loại mạng ở *Settings → Network & internet → Wi-Fi → (tên mạng) → Network profile type*.

Thử broker bằng hai cửa sổ khác:

```powershell
& "C:\Program Files\mosquitto\mosquitto_sub.exe" -h localhost -t "fioc/#" -v
```

```powershell
& "C:\Program Files\mosquitto\mosquitto_pub.exe" -h localhost -t "fioc/dev01/status" -m "online" -r
```

Cờ `-r` là **retained**: broker giữ tin cuối của topic đó, ai vào sau cũng nhận ngay. Firmware dùng cơ chế này cho `status`. Gửi JSON từ PowerShell dễ lỗi dấu nháy kép; cách chắc ăn là ghi JSON ra file rồi `mosquitto_pub -f tenfile.json`.

## 4. Flow `fioc_dashboard_flow.json`

File gốc `fioc_demo_flow.json` (debug node, mẫu ban đầu) được giữ nguyên. File dùng cho demo là `tools/dashboard/fioc_dashboard_flow.json`, có hai tab:

| Tab | Việc |
|---|---|
| **FIOC thiết bị giả** | Mỗi giây publish `data` giả vào `fioc/dev01/data`. 10 giây cuối mỗi phút AI2 giả `OPEN_WIRE`. Phát `event` khi AI2 / DI đổi trạng thái. Nghe `fioc/dev01/cmd`, trả `ack` ở `fioc/dev01/ack` và đổi DO giả trong `data`. Tự gửi `status = online` (retained) khi deploy; hai nút inject thủ công: `status = offline` và "gửi lệnh sai (ch=3)" để thử `rejected` |
| **FIOC dashboard** | Subscribe `fioc/dev01/data`, `status`, `event`, `ack`; tách dữ liệu, đưa vào các ô `ui-*`; tạo lệnh `cmd` từ công tắc |

Dữ liệu đi vòng qua Mosquitto kể cả với thiết bị giả (mqtt-out → broker → mqtt-in), như với board thật.

Trang dashboard (một trang, `/dashboard`):

| Nhóm | Node | Nội dung |
|---|---|---|
| Thiết bị dev01 | `ui-template` | Chip ONLINE / OFFLINE (từ `status`), mã thiết bị, **tuổi dữ liệu** (giây kể từ bản tin `data` cuối, tính theo giờ laptop lúc nhận, chữ đỏ khi quá 5 s), `seq` của AI1 |
| AI 4–20 mA | 2 × `ui-gauge` + `ui-template` | Đồng hồ AI1, AI2 (mA, 0–24). Khi `st` khác `OK` đồng hồ chuyển đỏ và hiện chip `⚠ <mã lỗi> — <tên tiếng Việt>`. Khi `OK`: vòng xanh trong 4–20, cam ngoài dải |
| Đồ thị | `ui-chart` | AI1 và AI2 theo thời gian, giữ 5 phút gần nhất |
| DI / DO | `ui-template` | Đèn ON/OFF cho DI1, DI2, DO1, DO2 (DO là trạng thái thiết bị báo trong `data`) |
| Điều khiển DO | 2 × `ui-switch` + `ui-template` | Công tắc DO1, DO2 gửi `{"id":"…","op":"do_set","ch":1,"on":true}` vào `fioc/dev01/cmd` (QoS 1). Danh sách kết quả: `ok` / `rejected` (kèm `reason`) / `error` / "đang chờ ack" / "không có ack sau 5 s". Công tắc chỉ phản ánh DO do thiết bị báo, không tự đổi khi chưa có ack |
| Nhật ký sự kiện | `ui-template` | 30 sự kiện gần nhất từ `fioc/dev01/event`, kèm giờ laptop lúc nhận |

Chỗ cần sửa khi định dạng thay đổi:

- **Dạng JSON của `data`:** chỉ sửa node `tách điểm đo` (`fn_split`). Các node khác nhận kết quả đã tách.
- **Dạng `status`:** node `tổng hợp thiết bị` (`fn_device`). Hiện chấp nhận chữ hoặc JSON; bắt đầu bằng `offline` thì là offline, ngược lại là online.
- **Dạng `event`:** node `ghi nhật ký sự kiện` (`fn_event`). Hiện hiển thị nguyên chữ, hoặc chuỗi JSON.
- **Mã thiết bị** `dev01` nằm ở 4 node `mqtt in`, node `tạo lệnh cmd`, `tổng hợp thiết bị` và các node của tab thiết bị giả (hai function, `mqtt in`, ba inject). Đổi mã thì sửa ở các chỗ đó.
- Bảng dịch mã lỗi sang tiếng Việt (`OPEN_WIRE` = đứt dây, …) nằm trong `fn_split`, dùng đúng danh sách `fio_status_t` của `ARCHITECTURE.md` mục 5.

## 5. Xem thử

1. Mở <http://localhost:1880/dashboard>. Đồng hồ nhảy mỗi giây, trạng thái `ONLINE`.
2. Chờ 10 giây cuối của phút: AI2 đỏ và hiện `OPEN_WIRE`.
3. Gạt công tắc DO1 / DO2: nhận `ok`, đèn DO đổi, nhật ký ghi sự kiện.
4. Bấm nút inject "gửi lệnh sai" (editor, tab thiết bị giả): kết quả `rejected`.
5. Tắt tab thiết bị giả (bấm đúp tên tab → Disabled → Deploy): tuổi dữ liệu tăng và chuyển đỏ. Bấm inject `status = offline` để thấy `OFFLINE`.
6. Xem thư chạy qua broker: `mosquitto_sub -h localhost -t "fioc/#" -v`.

## 6. Chuyển sang board thật

Topic và hướng gửi theo `ARCHITECTURE.md` mục 7.5, topic gốc `fioc/<device_id>/`:

| Topic | Hướng | Nội dung |
|---|---|---|
| `status` | board → laptop, retained | `online` + phiên bản, IP, uptime; LWT = `offline` |
| `data` | board → laptop | process image mỗi chu kỳ |
| `event` | board → laptop | lỗi xuất hiện / hết lỗi, DI đổi, DO đổi |
| `cmd` | laptop → board | lệnh |
| `ack` | board → laptop | kết quả lệnh |

**Cập nhật firmware 0.2.0 (14/12/2026, chưa nạp board):** AI có số mA thật (3 số lẻ) và `st` theo NE43 (`OK`, `UNDER_RANGE`, `OVER_RANGE`, `OPEN_WIRE`, `SHORT`, `COMM_ERROR`); DO có `st` `OVERLOAD` khi đang khóa lỗi; `t` là ms UTC và `tv: true` sau khi đồng bộ SNTP. `event` có thêm hai dạng: `{"type":"status","pt":"AI1","st":"OPEN_WIRE",...}` (điểm đổi trạng thái) và `{"type":"net","path":"eth|wifi","ip":...,"connects":N,...}` (mỗi lần nối broker); `do` có `src` thêm giá trị `failsafe`. `status` có thêm `net=eth|wifi`. `cmd` nhận thêm `{"id":..,"op":"do_reset","ch":1}`; `do_set` khi kênh đang khóa lỗi trả `ack` `rejected` / `fault latched`.

**Định dạng JSON của `data` trong flow là ĐỀ XUẤT** [RECOMMENDATION], chưa chốt: `ARCHITECTURE.md` chỉ nói "mỗi điểm gồm `v`, `st`, `seq`, `t`, `tv`". Flow dùng dạng:

```json
{"AI1":{"v":12.4,"st":"OK","seq":1234,"t":1796538871304,"tv":true},
 "AI2":{"v":0,"st":"OPEN_WIRE","seq":1234,"t":1796538871304,"tv":true},
 "DI1":{"v":1,"st":"OK", "...": "..."}}
```

**Firmware thật (code 08/12, build OK, chưa nạp board)** gửi: `status` = chữ `online fw=… ip=… rssi=…` (LWT `offline`); `event` = JSON `{"type":"di|do","ch":1,"on":true,["src":"mqtt|local",]"t":…,"tv":false}`; `data` đúng dạng trên với AI = `{"v":null,"st":"NOT_READY"}` (chưa có ADS1115), `tv` luôn `false` (chưa có SNTP); `ack` có thêm `reason` khi không `ok`: `bad json`, `bad id`, `unsupported op`, `bad ch`, `bad on`, `readback`. Đặt Wi-Fi và broker trên board bằng console: `wifi set <ssid> <mật khẩu>`, `mqtt set mqtt://<IP laptop>:1883`, rồi `reboot` (chi tiết `MQTT_DEVKIT_PLAN.md`).

Định dạng `status` và `event` vẫn chưa được GVHD chốt [UNKNOWN]. Thiết bị giả (tab Node-RED) gửi `status` là chữ `online` / `offline` và `event` là một dòng chữ tiếng Việt. `cmd` và `ack` theo đúng định dạng trong `ARCHITECTURE.md` mục 7.5; thiết bị giả chỉ hỗ trợ `op = do_set` (các `op` khác như `do_reset`, `get_status` được đáp `rejected`).

Các việc khi có board:

1. Lấy IP laptop: `ipconfig` (dòng IPv4 của card đang dùng). Đặt trong NVS của board `mqtt_uri = mqtt://<IP laptop>:1883`. IP do DHCP cấp có thể đổi; nên đặt IP tĩnh cho laptop hoặc "DHCP reservation" trên router.
2. **Tắt tab "FIOC thiết bị giả"** (bấm đúp tên tab → Disabled) để dữ liệu giả không lẫn với dữ liệu thật. Deploy lại. Nhớ gửi (hoặc để firmware gửi) `status` retained mới, vì bản `online` giả vẫn nằm trong broker.
3. Kiểm `mosquitto_sub -t "fioc/#" -v` thấy board gửi thư, rồi mới xem dashboard.

### Khi board đổi đường mạng (Ethernet ↔ Wi-Fi)

Quy tắc đường mạng (người dùng chốt 06/12/2026, `ARCHITECTURE.md` D-FW14): **cắm cáp Ethernet thì dùng Ethernet, không cắm cáp thì dùng Wi-Fi.** Ảnh hưởng tới phần laptop:

- **Laptop phải với tới board qua cả hai đường.** Cách dễ nhất: laptop, cổng LAN của board và Wi-Fi của board đều ở cùng một router (cùng dải IP). Nối thẳng laptop với board bằng dây không qua router thì không có DHCP, trừ khi đặt IP tĩnh hai đầu.
- **IP của board đổi** khi đổi đường. Dashboard không phụ thuộc IP của board (board gọi tới broker, không phải ngược lại).
- **Dashboard sẽ thấy một khoảng gián đoạn** lúc chuyển: `status` chuyển `offline` rồi `online`, tuổi dữ liệu tăng, đồ thị có khoảng trống. Thời gian gián đoạn là số đo cần ghi cho buổi demo (M3).
- `seq` của các điểm đo phải **tiếp tục tăng qua lần chuyển đường**. Nhìn `seq` trên dashboard là cách kiểm có mất mẫu không.
- Wi-Fi trường / ký túc xá thường bật *client isolation* [INFERRED: kiến thức chung, chưa kiểm tại nơi bạn dùng]. Nếu laptop và board cùng Wi-Fi mà không thông, thử router riêng hoặc hotspot điện thoại. ESP32-S3 chỉ dùng băng tần 2.4 GHz.

## 7. Khi bị lỗi

| Hiện tượng | Nguyên nhân hay gặp | Cách kiểm |
|---|---|---|
| Node `mqtt` trong Node-RED có chấm đỏ | Broker chưa chạy | Cửa sổ `mosquitto.exe` còn mở không? `Get-NetTCPConnection -LocalPort 1883` |
| `mosquitto.exe` báo cổng 1883 đang bị dùng | Dịch vụ `mosquitto` của installer đang chạy | Mục 2: `Stop-Service mosquitto` (admin) |
| Laptop tự publish/subscribe được nhưng ESP32 không vào | Broker chỉ nghe localhost, hoặc tường lửa, hoặc mạng loại Public | Cấu hình có `listener 1883`? Rule tường lửa (mục 3)? Loại mạng? |
| ESP32 báo kết nối bị từ chối ngay | Sai IP trong `mqtt_uri` (IP laptop đã đổi) | `ipconfig` lấy lại IP |
| `/dashboard` trống hoặc báo thiếu node | Chưa cài `@flowfuse/node-red-dashboard`, hoặc chưa Deploy | Manage palette; Deploy lại |
| Dữ liệu thật lẫn dữ liệu giả | Tab thiết bị giả còn bật | Disable tab, Deploy |
| Gạt công tắc mà không có `ack` | Chưa có thiết bị trả lời `cmd` (tab giả tắt, board chưa hỗ trợ) | Chờ 5 s thấy "không có ack"; `mosquitto_sub -t "fioc/dev01/#" -v` |
| Sau khi chuyển đường, dashboard đứng im | MQTT chưa kết nối lại | Log broker (`-v`): có kết nối mới từ IP mới không? Lỗi ở `task_cloud`, chưa phải dashboard |

**Thêm mật khẩu (tùy chọn, chưa thử):**

```powershell
& "C:\Program Files\mosquitto\mosquitto_passwd.exe" -c "$env:USERPROFILE\mosquitto\passwd" fioc
```

Rồi sửa `fioc.conf` thành:

```text
listener 1883
allow_anonymous false
password_file C:\Users\<tên bạn>\mosquitto\passwd
```

Sau đó điền cùng user/mật khẩu vào node broker của Node-RED (tab *Security*) và vào `mqtt_user` / `mqtt_pass` của board.

## 8. Tài liệu chính thức

- Mosquitto: <https://mosquitto.org/download/> (hướng dẫn Windows nằm trong file `README-windows.txt` đi kèm bản cài)
- Node-RED trên Windows: <https://nodered.org/docs/getting-started/windows>
- Dashboard 2.0: <https://dashboard.flowfuse.com/getting-started.html>
