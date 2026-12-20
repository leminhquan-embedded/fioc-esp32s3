# ThingsBoard Cloud: cầu nối từ Mosquitto qua Node-RED

Viết 20/12/2026, sau buổi dựng cầu nối với board thật. Nhãn: `[VERIFIED]` = đã thấy trên máy / board / giao diện ThingsBoard ngày 20/12; `[INFERRED]` = suy ra từ số liệu; `[UNKNOWN]` = chưa kiểm; `[RECOMMENDATION]` = đề xuất, chưa làm.

**Firmware không đổi.** Board vẫn publish `fioc/<id>/...` lên Mosquitto trên laptop như `ARCHITECTURE.md` mục 7.5. ThingsBoard là nơi xem thêm và lưu lịch sử, chạy song song với dashboard Node-RED (`DASHBOARD_SETUP.md`). Lý do chọn phương án lai: `tools/dashboard/SO_SANH_NODERED_THINGSBOARD.md` mục 5.

## 1. Trạng thái

| Hạng mục | Mức |
|---|---|
| Node A (ES35 + AI1) → ESP-NOW → board B → Mosquitto → Node-RED → ThingsBoard Cloud | **Chạy được trên board thật** [VERIFIED 20/12, khoảng 02:45]: `fioc-node01` có Latest telemetry TEMP, HUM, AI1, AI2 và các khóa `*_st` |
| Dashboard ThingsBoard "FIOC" | Đã dựng [VERIFIED]: 2 gauge AI, 2 đồ thị, thẻ TEMP/HUM, bảng trạng thái, bảng Alarms |
| Alarm rule | **Chưa tạo** (mục 6) |
| status online/offline → attribute | **Chưa làm** (mục 4.3) |
| Dữ liệu riêng của gateway (`fioc/dev01/data`: AI/DI/DO trên board B) | **Chưa đưa lên** (mục 8) |
| Chiều lệnh (RPC → `cmd` → DO) | Chưa làm, ngoài phạm vi đợt này |
| Chạy lâu dài | Chưa đo |

Phiên bản ThingsBoard: chân trang ghi `ThingsBoard v.4.4.2.1PAAS`, cụm North America (`thingsboard.cloud`) [VERIFIED].

## 2. Sơ đồ

```text
[Node A: ES35-SW + AI1] --ESP-NOW--> [Board B gateway] --Wi-Fi/MQTT 1883--> [Mosquitto trên laptop, fioc.conf]
                                                                                   |
                                                    Node-RED: fioc/node01/data ----+
                                                    -> làm phẳng + giới hạn tần suất
                                                    -> v1/gateway/telemetry (MQTT TLS 8883, username = token fioc-gw01)
                                                                                   v
                                                                     [ThingsBoard Cloud]
                                                                      fioc-gw01 (Is gateway)
                                                                      └─ fioc-node01 (tự tạo)
```

**Laptop phải bật** suốt thời gian chạy: Mosquitto và Node-RED đều nằm trên laptop. Muốn bỏ laptop thì firmware phải tự gửi lên ThingsBoard (username = token, topic `v1/...`, JSON phẳng); việc đó đổi kiến trúc, cần hỏi GVHD trước.

## 3. Thiết bị trên ThingsBoard

| Device | Loại | Ghi chú |
|---|---|---|
| `fioc-gw01` | **Is gateway** | Một token duy nhất, đặt trong Node-RED. Node-RED gửi thay mọi thiết bị qua Gateway MQTT API |
| `fioc-node01` | Device con | **Tự tạo** khi gateway gửi `v1/gateway/connect` `{"device":"fioc-node01"}` [VERIFIED] hoặc bản tin telemetry đầu tiên |

Quy ước tên: `fioc-` + `<id>` trong topic (`fioc/node01/...` → `fioc-node01`). Device `fioc-dev01` cũ (tạo 08/12, kiểu device thường) không dùng nữa.

Token nằm trong `flows_cred.json` của Node-RED, **không** nằm trong file flow xuất ra. Không ghi token vào repo hay báo cáo. Token của `fioc-gw01` đã xuất hiện trong lịch sử chat ngày 20/12; người dùng quyết định không đổi (20/12). Trước khi công khai ảnh chụp, che token nếu có.

## 4. Flow Node-RED (tab "FIOC → ThingsBoard")

`mqtt in` (`fioc/node01/data`, broker `localhost:1883`, Output = parsed JSON) → `function` "làm phẳng + giới hạn tần suất" → `mqtt out` "TB gateway" (Topic **để trống**, QoS 1, server `mqtt.thingsboard.cloud:8883` TLS) + `debug`.

Ô Topic của `mqtt out` phải để trống: nếu có chữ, Node-RED bỏ qua `msg.topic` [VERIFIED: gợi ý ngay trong hộp thoại của Node-RED].

### 4.1 Code node `function` (bản chạy 20/12)

Bản dưới đây ghép từ các lần sửa trong buổi 20/12 (POINTS của node01, bỏ điều kiện `tv`, Gateway API, chu kỳ 10 s, bỏ giá trị khi `OPEN_WIRE`). Bản thật nằm trong Node-RED; khi Export ra `tools/dashboard/fioc_thingsboard_bridge_flow.json` thì lấy bản đó làm chuẩn.

```js
// fioc/<id>/data -> v1/gateway/telemetry cho ThingsBoard (Gateway MQTT API).
// Giá trị số: khóa <TÊN>; trạng thái: khóa <TÊN>_st, chỉ gửi khi ĐỔI (và lần đầu sau Deploy).
// Kênh đang OPEN_WIRE: không gửi số (0 mA vô nghĩa, tốn hạn mức), vẫn gửi <TÊN>_st.
const POINTS = ['TEMP', 'HUM', 'AI1', 'AI2'];
const interval = (Number(env.get('TB_INTERVAL_S')) || 10) * 1000;
const d = msg.payload;
if (!d || typeof d !== 'object') { return null; }

const now = Date.now();
const last = context.get('lastSent') || 0;
const lastSt = context.get('lastSt') || {};
let stChanged = false;
for (const k of POINTS) {
    if (d[k] && typeof d[k].st === 'string' && lastSt[k] !== d[k].st) { stChanged = true; }
}
if (!stChanged && (now - last) < interval) { return null; }

const values = {};
let ts = null;
for (const k of POINTS) {
    const p = d[k];
    if (!p || typeof p !== 'object') { continue; }
    if (typeof p.v === 'number' && p.st !== 'OPEN_WIRE') { values[k] = p.v; }
    if (typeof p.st === 'string' && lastSt[k] !== p.st) { values[k + '_st'] = p.st; lastSt[k] = p.st; }
    if (ts === null && typeof p.t === 'number' && p.t > 1e12) { ts = p.t; }   // chỉ khi board đã có giờ thật
}
if (Object.keys(values).length === 0) { return null; }
context.set('lastSent', now);
context.set('lastSt', lastSt);

const dev = 'fioc-' + msg.topic.split('/')[1];
msg.topic = 'v1/gateway/telemetry';
msg.qos = 1;
msg.retain = false;
msg.payload = { [dev]: [ { ts: ts || now, values: values } ] };
node.status({ fill: 'green', shape: 'dot', text: 'gửi ' + Object.keys(values).length + ' khoá ' + new Date(now).toLocaleTimeString() });
return msg;
```

Ghi chú:
- Node A gửi `t` là uptime (`tv:false`), nên `ts` lấy giờ laptop (`now`). Sai lệch cỡ độ trễ mạng, chấp nhận được.
- `lastSt` nằm trong bộ nhớ: mỗi lần **Deploy** thì bị xóa, bản tin kế tiếp gửi lại đủ `*_st`. Dùng cách này khi vừa tạo alarm rule mới (mục 6).
- [RECOMMENDATION] Nếu muốn AI1 đứt dây thì kim gauge rơi về 0 (vùng đỏ) mà AI2 bỏ trống vẫn không tốn hạn mức, đổi điều kiện thành `typeof p.v === 'number' && (k !== 'AI2' || p.st !== 'OPEN_WIRE')`.

### 4.2 Lưu flow về repo

Node-RED: ☰ → Export → **current flow**, **formatted** → Download → đổi tên thành `fioc_thingsboard_bridge_flow.json` → chép đè vào `tools/dashboard/`. Hộp thoại Export của Node-RED 5 không xuất credentials, nhưng vẫn mở file tìm thử vài ký tự đầu của token để chắc chắn.

File trong repo hiện vẫn là bản 08/12 (dev01, `v1/devices/me/telemetry`, chu kỳ 5 s) cho đến khi export đè.

### 4.3 [RECOMMENDATION] Nhánh status → attribute (chưa làm)

`mqtt in` topic `fioc/+/status`, Output = **a String** → `function`:

```js
const dev = 'fioc-' + msg.topic.split('/')[1];
msg.topic = 'v1/gateway/attributes';
msg.qos = 1;
msg.retain = false;
msg.payload = { [dev]: { status: String(msg.payload) } };   // "online" / "offline" (LWT của board)
return msg;
```

→ nối vào cùng `mqtt out` "TB gateway". Kiểm: `fioc-node01` → Attributes → Client attributes có `status`. Rút nguồn node A khoảng 10 s thì `status = offline` (STALE của gateway, `BRINGUP_V2.md`). Dạng payload theo hiểu biết về Gateway MQTT API, chưa đối chiếu trang tài liệu hiện hành [UNKNOWN].

## 5. Hạn mức gói Free

Số đọc trên trang **API usage** ngày 20/12 khoảng 03:50, sau chừng 1 giờ chạy ở chu kỳ 5 s [VERIFIED]:

| Mục | Đã dùng / giới hạn |
|---|---|
| Transport messages | 661 / 500K |
| Transport data points | 2,6K / 1M |
| Data points storage days | 78,9K / 30M |
| Rule Engine executions | 2K / 3M |
| JavaScript function executions | 0 / 100K |
| Created alarms | 0 / 200 |
| Devices / Dashboards | 2 / 5 và 1 / 5 |

Suy ra [INFERRED]:
- Mỗi bản tin khoảng 4 data point (2,6K / 661). Data point là giới hạn chặt nhất, không phải số bản tin.
- "Storage days" ≈ data point × 30 (78,9K ≈ 2,6K × 30), nên giới hạn 30M cũng quy ra khoảng 1M điểm.

| Chu kỳ | Bản tin / tháng | Data point / tháng |
|---|---|---|
| 5 s, 4 điểm | ~518K (vượt) | ~2,07M (vượt) |
| 10 s, 4 điểm | ~259K | ~1,04M (vượt nhẹ) |
| **10 s, bỏ AI2 khi OPEN_WIRE (đang dùng)** | ~259K | **~780K** |
| 15 s, 4 điểm | ~173K | ~690K |

[UNKNOWN] Hạn mức reset theo tháng dương lịch hay theo ngày đăng ký. Kiểm lại trang API usage sau vài ngày.

### 5.1 Cách tự tính để không tràn hạn mức

Ký hiệu: `T` = chu kỳ gửi (giây, `TB_INTERVAL_S`), `N` = số điểm dữ liệu trong mỗi bản tin. Một tháng có 30 × 86 400 = 2 592 000 s.

```
bản tin / tháng      = 2 592 000 / T
data point / tháng   = 2 592 000 / T × N
```

Giới hạn Free cần canh [VERIFIED trên trang API usage]: **data point 1M/tháng** (chặt nhất), transport messages 500K/tháng.

Cách đếm `N` với flow hiện tại [INFERRED từ code function]:
- TEMP, HUM, AI1: luôn gửi, tính 3 điểm.
- AI2: chỉ tính khi **không** OPEN_WIRE. Hiện AI2 chưa nối cảm biến nên N = 3. Nối cảm biến AI2 thì N = 4.
- Các khoá `*_st`: chỉ gửi khi đổi trạng thái, mỗi lần đổi +1 điểm cho mỗi khoá. Gần như không đáng kể, trừ lúc cảm biến chập chờn.

Chu kỳ tối thiểu để vừa hạn mức (không có dự phòng) và khi chừa 20% dự phòng:

| N | T tối thiểu (vừa 1M) | T khuyến nghị (dùng ≤ 80% = 800K) |
|---|---|---|
| 3 | 7,8 s | 9,7 s → dùng **10 s** |
| 4 | 10,4 s | 13,0 s → dùng **15 s** |
| 6 (thêm 3 điểm gateway) | 15,6 s | 19,4 s → dùng **20 s** |

Quy tắc nhanh: **đổi N thì tính lại T**. Công thức nhanh: `T ≥ 2 592 000 × N / 800 000 ≈ 3,24 × N` giây.

Hai thói quen giúp không bao giờ tràn:
1. **Chỉ chạy khi cần.** Ở T = 10 s, N = 3, một giờ chỉ tốn 1 080 điểm. Buổi bảo vệ 3 giờ ≈ 3 240 điểm (0,3% hạn mức). Không demo thì **tắt node `TB gateway`** hoặc đóng Node-RED, đừng để treo cả tháng.
2. **Nhìn trang API usage** (ThingsBoard → avatar → *Usage* hoặc trang API usage trong Home) sau 1–2 ngày chạy, nhân tỉ lệ ra cả tháng. Con số ngoài 80% thì tăng `TB_INTERVAL_S`.

Alarm (Warning, Major hay Critical) tốn gì? [VERIFIED trên trang API usage 20/12 04:20, sau khi `AI2 lỗi` nổ]:
- **Created alarms: 1 / 200.** Mỗi alarm được tạo tính 1 lượt, mức Severity không ảnh hưởng. Alarm đang Active mà lỗi kéo dài thì **không** sinh thêm; chỉ khi Cleared rồi lỗi quay lại mới tạo alarm mới (tính thêm 1).
- **Data point: không tốn.** Alarm không phải telemetry (ở thời điểm đo: 2,9K / 1M).
- **Rule Engine executions:** 2,3K / 3M, gần như không đáng kể.
- **Email / SMS: đang Disabled**, nên alarm chỉ hiện trong bảng Alarms, không gửi thông báo ra ngoài, không tốn gì thêm.

Hạn mức khác cần để ý:
- **Created alarms 200:** mỗi lần alarm Cleared rồi tạo lại tính là một alarm mới. Cảm biến chập chờn (OK ↔ OPEN_WIRE liên tục) có thể đốt 200 lượt trong vài giờ. Lúc thử nhớ cắm chắc dây; thấy bảng Alarms nhảy liên tục thì tắt flow.
- **Devices 5, Dashboards 5:** đang dùng 2/5 và 1/5.
- Khi vượt hạn mức, ThingsBoard từ chối dữ liệu mới (UNKNOWN: chặn ngay hay chỉ cảnh báo). Dữ liệu cũ vẫn xem được. Mosquitto và Node-RED vẫn chạy, nên trình diễn trên Node-RED dashboard không bị ảnh hưởng.

Thêm dữ liệu của gateway (`fioc/dev01/data`, 6 điểm) ở cùng chu kỳ sẽ vượt hạn mức; phải giảm tần suất (mục 8).

## 6. Alarm rule (đã tạo 20/12, kèm hướng dẫn tự tạo thêm)

### 6.1 Hiện trạng [VERIFIED]

Trên `fioc-node01` → tab **Alarm rules** có 2 rule (do Claude tạo bằng Chrome đêm 20/12):

| Alarm type | Điều kiện tạo | Severity | Điều kiện xóa |
|---|---|---|---|
| `AI1 lỗi` | `AI1_st` **not equal** `OK` | Major | `AI1_st` **equal** `OK` |
| `AI2 lỗi` | `AI2_st` **not equal** `OK` | Warning (AI2 chưa nối cảm biến, có chủ ý) | `AI2_st` **equal** `OK` |

Kiểm chứng: `AI2 lỗi` (Warning) tự hiện **Active Unacknowledged** trong bảng Alarms của dashboard lúc 04:11:56, vì `AI2_st` đang là `OPEN_WIRE`. Rule `AI1 lỗi` đã lưu nhưng **chưa thử** (cần rút dây AI1, mục 6.3).

### 6.2 Hướng dẫn tạo một alarm rule mới (làm tay, từng bước)

Ví dụ: cảnh báo `Nhiệt độ cao` khi `TEMP_st` khác `OK`. Đổi tên key cho khác điều kiện. Làm trên thiết bị (tên `fioc-node01`), không cần động vào Node-RED hay firmware.

1. ThingsBoard → **Devices & assets → Devices** → bấm dòng `fioc-node01` (panel chi tiết mở bên phải).
2. Chọn tab **Alarm rules** → bấm dấu **+** ở góc trên bên phải bảng.
3. Hộp thoại **Alarm rule**:
   1. **Alarm type**: gõ tên, ví dụ `Nhiệt độ cao` (tên này hiện ở cột *Type* trong bảng Alarms).
   2. **Arguments** → **Add argument**: *Name* = `TEMP_st`, *Entity type* = Current entity, *Type* = **Latest telemetry**, *Key* = `TEMP_st`, *Default value* = `OK` → **Add**. (Argument là "biến" để điều kiện đọc. Key phải trùng tên khoá telemetry; mở tab *Latest telemetry* của thiết bị để xem tên khoá có đúng chữ hoa chữ thường.)
   3. **Trigger conditions**: chọn **Severity** (Critical / Major / Minor / Warning / Indeterminate) → bấm bút chì ở dòng **Condition** → **Add condition** → **Add argument filter** → chọn argument `TEMP_st`, kiểu chuỗi, toán tử **not equal**, giá trị `OK` → **Add** → **Save**.
   4. **Clear condition** → **Add clear condition** → **Add condition** → **Add argument filter**: `TEMP_st` **equal** `OK` → **Add** → **Save**. Bỏ qua bước này thì alarm không tự tắt khi hết lỗi, phải bấm tay.
   5. Kéo xuống cuối hộp thoại, bấm **Add**.
4. Danh sách tab **Alarm rules** hiện thêm một dòng với đúng *Severity* và dấu tick *Clear condition* là xong.

Mẹo:
- Muốn tạo rule giống rule cũ: biểu tượng đầu tiên ở cuối dòng là **Copy alarm rule configuration**; **bút chì** mới là sửa. Lần đầu mình bấm nhầm bút chì (hiện hộp *Apply*), hủy bằng **Cancel** là không mất gì.
- Điều kiện theo **số** (ví dụ `TEMP` > 35): trong *Add argument filter* chọn argument kiểu **numeric**, toán tử `greater`, nhập 35. Argument phải trỏ vào `TEMP` chứ không phải `TEMP_st`.
- **Severity quyết định màu** trong bảng Alarms: Warning vàng, Major cam, Critical đỏ.
- Chỉ tạo đúng cái cần. Mỗi alarm sinh ra tốn 1/200 lượt (mục 5.1).

### 6.3 Thử alarm AI1 (cần làm tay, mất 1 phút)

1. Mở dashboard `FIOC`, nhìn bảng **Alarms**.
2. Rút dây tín hiệu cảm biến DO khỏi AI1 khoảng 10 s. Firmware báo `OPEN_WIRE` (dòng < 3,6 mA) → `AI1_st` đổi → `AI1 lỗi` Major hiện Active, đồng hồ AI1 về 0.
3. Cắm lại chắc chắn → `AI1_st` về `OK` → alarm sang **Cleared**.
4. Chụp ảnh lúc Active cho báo cáo (`thingsboard_alarm_ai1.png`).

Cách xử lý alarm trong bảng: dấu ✓ = **Acknowledge** (đã biết), dấu ✕ = **Clear** (xoá tay). Không cần bấm gì cả vẫn tự Cleared khi hết lỗi.

## 7. Dashboard "FIOC" đã dựng

| Widget | Key | Cài đặt chính |
|---|---|---|
| Radial gauge "AI1 – DO" | `AI1` | Thang 0–24 mA, Major ticks count 6 (vạch 0, 4, …, 24), minor 4. Highlights theo ngưỡng firmware (`libraries/loop_4_20/loop_4_20.h`): 0–3,6 đỏ (`OPEN_WIRE`), 3,6–3,8 cam, **3,8–20,5 xanh (OK)**, 20,5–21 cam, 21–24 đỏ (`SHORT`). Decimals 2 |
| Radial gauge "AI2" | `AI2` | Như AI1 |
| Time series "Dòng 4–20 mA" | `AI1`, `AI2` | Trục 0–24 |
| Time series "Nhiệt độ / độ ẩm (ES35)" | `TEMP` (trục trái), `HUM` (trục phải) | Trục cố định để không phóng to dao động nhỏ |
| Value card Temperature / Humidity | `TEMP`, `HUM` | Decimals 1 |
| Attributes card "Trạng thái điểm đo" | `*_st` | |
| Alarms table | alarm của `fioc-node01` | Trống cho tới khi có alarm rule |

Còn chỉnh: trục HUM đặt max 100 (đang tự lên 200); bỏ `AI2` khỏi đồ thị "Dòng 4–20 mA" để mất trục thừa 0–1.

**Cảm biến trên AI1** ghi là ES-DO-WT-01 (`BRINGUP_V2.md`). "DO" nhiều khả năng là oxy hòa tan [INFERRED, chưa có datasheet]. Dashboard đang hiện **mA**. Khi có dải đo trong datasheet, đổi đơn vị ở widget bằng post-processing, ví dụ `return (value - 4) / 16 * MAX;` (MAX = giá trị ứng với 20 mA); dữ liệu lưu trong ThingsBoard vẫn là mA.

## 8. [RECOMMENDATION] Đưa cả dữ liệu gateway lên (chưa làm, chưa thử)

Đổi `mqtt in` thành `fioc/+/data` và dùng bản `function` dưới đây: không cố định `POINTS`, nhớ `lastSent` / `lastSt` **theo từng thiết bị** (bản ở mục 4.1 dùng chung một bộ nhớ, nhiều thiết bị sẽ chặn trạng thái của nhau). Board B sẽ hiện thành device con `fioc-dev01`.

```js
const interval = (Number(env.get('TB_INTERVAL_S')) || 10) * 1000;
const d = msg.payload;
if (!d || typeof d !== 'object') { return null; }
const id = msg.topic.split('/')[1];                 // dev01, node01, ...
const now = Date.now();
const sentAll = context.get('lastSent') || {};
const stAll = context.get('lastSt') || {};
const lastSt = stAll[id] || {};

let stChanged = false;
for (const [k, p] of Object.entries(d)) {
    if (p && typeof p.st === 'string' && lastSt[k] !== p.st) { stChanged = true; }
}
if (!stChanged && (now - (sentAll[id] || 0)) < interval) { return null; }

const values = {};
let ts = null;
for (const [k, p] of Object.entries(d)) {
    if (!p || typeof p !== 'object') { continue; }
    if (typeof p.v === 'number' && p.st !== 'OPEN_WIRE') { values[k] = p.v; }
    if (typeof p.st === 'string' && lastSt[k] !== p.st) { values[k + '_st'] = p.st; lastSt[k] = p.st; }
    if (ts === null && p.tv === true && typeof p.t === 'number') { ts = p.t; }
}
if (Object.keys(values).length === 0) { return null; }
sentAll[id] = now;
stAll[id] = lastSt;
context.set('lastSent', sentAll);
context.set('lastSt', stAll);

msg.topic = 'v1/gateway/telemetry';
msg.qos = 1;
msg.retain = false;
msg.payload = { ['fioc-' + id]: [ { ts: ts || now, values: values } ] };
node.status({ fill: 'green', shape: 'dot', text: id + ': ' + Object.keys(values).length + ' khoá' });
return msg;
```

Hạn mức: dev01 thêm 6 điểm mỗi lần gửi. Ở 10 s, tổng khoảng 10 điểm × 8 640 lần/ngày ≈ 2,6M/tháng, vượt xa. Phải đặt `TB_INTERVAL_S` khoảng 30 (≈ 860K/tháng) hoặc chỉ gửi dev01 khi demo.

## 9. Lỗi gặp khi dựng (20/12)

| # | Triệu chứng | Nguyên nhân | Xử lý |
|---|---|---|---|
| 1 | Board báo `đã nối broker mqtt://192.168.1.16:1883`, `mosquitto.exe -v` thấy board publish `fioc/node01/data`, nhưng Node-RED và `mosquitto_sub -h localhost` không nhận gì | **Hai broker cùng chạy** [VERIFIED `netstat`]: service Mosquitto (cấu hình mặc định) nghe `127.0.0.1:1883`, bản `fioc.conf` nghe `0.0.0.0:1883`. Board vào bản `fioc.conf`; mọi client dùng `localhost` vào service, broker trống. Dữ liệu `fioc/dev01/data` thấy được lúc đó là của tab "FIOC thiết bị giả" | Dừng service Mosquitto, đặt Startup type **Manual**. Kiểm: `netstat -ano \| findstr :1883 \| findstr LISTENING` chỉ còn một PID. `DASHBOARD_SETUP.md` mục 2 đã cảnh báo service có thể tự bật lại sau khi khởi động máy |
| 2 | `mosquitto_pub` báo "not recognized" | Cửa sổ là PowerShell; PowerShell không chạy chương trình ở thư mục hiện tại | Dùng CMD, hoặc `.\mosquitto_pub`, hoặc đường dẫn đầy đủ |
| 3 | `v1/gateway/connect` trả `CONNACK (5) not authorised` | Chạy nguyên chữ `<TOKEN_gw01>` | Thay token thật |
| 4 | Debug Node-RED vẫn hiện `v1/devices/me/telemetry` của dev01 | Có hai tab "FIOC → ThingsBoard" (bản import 08/12 vẫn đang chạy) | Xóa tab thừa, sửa ba node của tab còn lại |
| 5 | Board B khởi động lại khi mở `idf.py monitor` | Monitor kéo DTR/RTS | Không phải lỗi firmware. Khi đo chạy dài, mốc dừng là lúc mở monitor. Đóng monitor không reset |

Lần `mosquitto_sub -h localhost` không thấy `fioc/node01` (khoảng 02:30) được giải thích bằng lỗi 1 [INFERRED]: client `localhost` vào broker trống. Board B bị reset khi mở monitor ngay sau đó, nên không kiểm được thêm. Nếu lặp lại: thử `-h <IP laptop>` và gõ `mqtt` trên console board **trước khi** reset.

## 10. Việc còn lại

1. Tạo alarm rule (mục 6), chụp ảnh alarm Active cho Chương 7.
2. Nhánh status → attribute (mục 4.3).
3. Export flow đè `tools/dashboard/fioc_thingsboard_bridge_flow.json` (mục 4.2).
4. Chỉnh trục HUM, bỏ AI2 khỏi đồ thị AI (mục 7).
5. Xin datasheet ES-DO-WT-01 để đổi AI1 sang đơn vị đo thật.
6. Báo GVHD đã thêm ThingsBoard song song Node-RED.
7. Tập demo khi đổi mạng (hotspot điện thoại): `tools/LENH_DEMO.txt`.
