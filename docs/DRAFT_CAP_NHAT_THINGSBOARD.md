# Bản nháp: cập nhật tài liệu và báo cáo sau buổi ThingsBoard 20/12/2026

File tạm, Claude soạn 20/12 cho người dùng tự áp vào (người dùng sửa trong VS Code). **Áp xong thì xóa file này.** Nội dung chi tiết, số liệu và nguồn nằm ở `docs/THINGSBOARD_SETUP.md`.

Mỗi mục ghi: file đích, chỗ chèn, đoạn văn bản. Không có mục nào đụng tới mã nguồn firmware.

---

## A. `docs/BRINGUP_V2.md`, bảng "Kết quả (điền khi chạy)"

Chèn **trước** dòng `| OPEN_WIRE AI1, đối chiếu VOM / hiệu chuẩn AI, DI/DO, Ethernet | | Chưa thử | |`:

```markdown
| node01 → Mosquitto → Node-RED → ThingsBoard Cloud | 20/12/2026 | Đạt | Node-RED chuyển `fioc/node01/data` sang Gateway MQTT API (device gateway `fioc-gw01`, device con `fioc-node01` tự tạo). Latest telemetry TEMP 27.7 °C, HUM 37.3 %RH, AI1 11.799 mA, AI2_st OPEN_WIRE. Firmware không đổi. Chi tiết: `THINGSBOARD_SETUP.md` |
| Node A chạy liên tục | 18/12 → 20/12/2026 | Đạt | `seq` của node01 lên 44 760 lúc ~02:40 ngày 20/12, chưa đếm lại từ 0 (≈ 25 h với chu kỳ 2 s) [INFERRED từ `seq`]. Board B bị reset ~02:40 khi mở `idf.py monitor` (monitor kéo DTR/RTS), không phải tự khởi động lại |
```

Dưới bảng "Lỗi firmware tìm thấy khi bring-up", thêm một bảng mới (không phải lỗi firmware nên tách riêng):

```markdown
### Lỗi môi trường trên laptop (không phải firmware)

| # | Ngày | Triệu chứng | Nguyên nhân | Sửa |
|---|---|---|---|---|
| E1 | 20/12/2026 | Board báo đã nối broker, `mosquitto.exe -v` thấy board publish, nhưng Node-RED và `mosquitto_sub -h localhost` không nhận gì | Hai broker cùng chạy: service Mosquitto (cấu hình mặc định) nghe `127.0.0.1:1883`, bản `fioc.conf` nghe `0.0.0.0:1883` [VERIFIED `netstat`]. Client `localhost` vào broker trống | Dừng service, Startup type Manual. Kiểm `netstat -ano \| findstr :1883` chỉ còn một PID |
```

---

## B. `README.md` (firmware), bảng "Trạng thái"

Thay dòng `| Chạy trên board v2 | ...` bằng:

```markdown
| Chạy trên board v2 | **Đã nạp 2 board** (18–19/12): RS485 ES35, AI1, ESP-NOW node → gateway, MQTT lên Mosquitto đều chạy. 20/12: dữ liệu node01 lên ThingsBoard Cloud qua cầu Node-RED (firmware không đổi). Kết quả và lỗi đã sửa ở `docs/BRINGUP_V2.md` mục "Kết quả"; ThingsBoard ở `docs/THINGSBOARD_SETUP.md` |
```

Danh sách tài liệu đầu README, thêm một dòng:

```markdown
- ThingsBoard Cloud (cầu Node-RED, hạn mức, lỗi hay gặp): [docs/THINGSBOARD_SETUP.md](docs/THINGSBOARD_SETUP.md)
```

---

## C. `docs/ARCHITECTURE.md`

Mục 7.5 "Mạng và MQTT", thêm gạch đầu dòng cuối:

```markdown
- **Phía máy tính (20/12):** ngoài dashboard Node-RED, một flow Node-RED chuyển `fioc/node01/data` lên ThingsBoard Cloud qua Gateway MQTT API (`THINGSBOARD_SETUP.md`). Firmware không biết ThingsBoard; topic và định dạng ở mục này giữ nguyên. Gửi thẳng từ firmware lên ThingsBoard (bỏ laptop) là thay đổi kiến trúc, chưa quyết.
```

Mục 11 "Việc còn mở", nhóm **Firmware**, thêm:

```markdown
- Dashboard: ThingsBoard đang chạy song song Node-RED (20/12) nhưng chưa hỏi GVHD có chấp nhận không; `ch05` của báo cáo vẫn ghi Node-RED là giao diện chính.
```

---

## D. `tools/dashboard/SO_SANH_NODERED_THINGSBOARD.md`, cuối mục 5

```markdown
**Đã làm 20/12/2026** với board thật, khác bản đề xuất ở hai điểm: (1) dùng **Gateway MQTT API** (`v1/gateway/telemetry`, một token cho device gateway `fioc-gw01`, device con tự tạo) thay vì `v1/devices/me/telemetry` mỗi device một token; (2) nguồn là `fioc/node01/data` (ES35 + AI1 thật) thay vì `fioc/dev01/data`. Hạn mức gói Free đo thực tế: giới hạn chặt nhất là data point (1M), không phải số bản tin. Chi tiết: `docs/THINGSBOARD_SETUP.md`.
```

---

## E. Báo cáo `70_VIET_BAO_CAO/`

Chỉ áp **sau khi GVHD đồng ý** có ThingsBoard trong báo cáo (bước G). Văn phong theo chương hiện có.

### E1. `chapters/ch05_phan_mem.tex`, mục `\section{Phần mềm giám sát}`

Chèn sau đoạn đầu (trước dòng `% Cập nhật mục này ...`, rồi xóa dòng chú thích đó):

```latex
Ngoài hai giao diện trên, dữ liệu còn được đưa lên nền tảng ThingsBoard Cloud~\cite{thingsboard-gw} để lưu lịch sử và xem từ xa. Firmware không thay đổi: một flow Node-RED đọc topic \code{fioc/node01/data} từ Mosquitto, tách mỗi điểm thành một giá trị số và một khóa trạng thái (\code{AI1}, \code{AI1_st}, \ldots), rồi gửi lên ThingsBoard qua Gateway MQTT API bằng một access token duy nhất của thiết bị gateway. Thiết bị con tương ứng với node được ThingsBoard tạo tự động theo tên trong bản tin. Để giữ trong hạn mức của gói miễn phí, flow chỉ gửi giá trị mỗi \SI{10}{\second}, gửi khóa trạng thái ngay khi trạng thái thay đổi, và bỏ giá trị của kênh đang hở mạch. Ngưỡng màu trên đồng hồ AI của dashboard trùng với ngưỡng phân loại dòng vòng trong firmware. Hai quy tắc cảnh báo được đặt trên thiết bị: \code{AI1 lỗi} (mức Major) và \code{AI2 lỗi} (mức Warning) được tạo khi khóa trạng thái tương ứng khác \code{OK} và tự xóa khi trạng thái trở lại \code{OK}.
```

### E2. `chapters/ch06_kiem_thu.tex`, sau dòng `\textbf{T-DASH-1:} ...`

```latex
\textbf{T-DASH-2:} dữ liệu thật từ node (ES35-SW và AI1) đi qua gateway, Mosquitto và Node-RED lên ThingsBoard Cloud; kiểm bằng bảng giá trị mới nhất của thiết bị và dashboard trên ThingsBoard; kết quả ở Mục~\ref{sec:tuongtac}.

\textbf{T-DASH-3:} rút dây cảm biến khỏi kênh AI1 khoảng \SI{10}{\second}; kỳ vọng firmware báo \code{OPEN_WIRE}, \code{AI1 lỗi} (Major) hiện Active trong bảng Alarms của ThingsBoard, và tự chuyển Cleared khi cắm lại dây; kết quả ở Mục~\ref{sec:tuongtac}.
```

### E3. `chapters/ch07_ket_qua.tex`, mục `\section{Kịch bản tương tác người dùng}`

Thay `\cho{Ảnh dashboard với thiết bị thật}` bằng đoạn sau, rồi thêm hình (cần chụp ảnh trước, bước H):

```latex
Với thiết bị thật, dữ liệu của node gồm nhiệt độ, độ ẩm từ ES35-SW và dòng vòng của kênh AI1 được hiển thị trên dashboard ThingsBoard (Hình~\ref{fig:dashboard-tb}). Kênh AI1 nối cảm biến ES-DO-WT-01 đo được khoảng \SI{11.8}{\milli\ampere}, nằm trong vùng làm việc; kênh AI2 bỏ trống được báo \code{OPEN_WIRE} trong bảng trạng thái. Về cảnh báo, kênh AI2 chưa nối cảm biến có trạng thái \code{OPEN_WIRE} nên alarm \code{AI2 lỗi} (Warning) tự xuất hiện trong bảng Alarms ngay khi quy tắc được tạo. Khi rút dây cảm biến khỏi AI1 khoảng \SI{10}{\second}, \cho{kết quả: alarm AI1 lỗi mức Major có/không hiện, thời gian từ lúc rút dây đến lúc hiện alarm, alarm tự Cleared sau khi cắm lại (Hình~\ref{fig:alarm-ai1})}. \cho{Dữ liệu chạy liên tục khoảng 2 ngày: số bản tin, số điểm dữ liệu, số lần mất kết nối, ghi từ trang API usage}.

\begin{figure}[htbp]
    \centering
    \includegraphics[width=0.9\linewidth]{figures/dashboard_thingsboard.png}
    \caption{Dashboard ThingsBoard với dữ liệu thật từ node (ES35-SW và AI1)}
    \label{fig:dashboard-tb}
\end{figure}

\begin{figure}[htbp]
    \centering
    \includegraphics[width=0.9\linewidth]{figures/thingsboard_alarm_ai1.png}
    \caption{Bảng Alarms của ThingsBoard khi rút dây cảm biến khỏi AI1}
    \label{fig:alarm-ai1}
\end{figure}
```

`\SI{...}{\milli\ampere}` đã dùng ở `ch01` (siunitx, dấu thập phân phẩy), nên in ra `11,8 mA`.

### E4. `refs/tai_lieu.bib`

```bibtex
@online{thingsboard-gw,
  title   = {{ThingsBoard: Gateway MQTT API}},
  url     = {https://thingsboard.io/docs/reference/gateway-mqtt-api/},
  urldate = {2026-12-20},
}
```

[UNKNOWN] URL trên là theo trí nhớ của Claude, chưa mở kiểm. Mở trang, sửa URL/tiêu đề cho đúng rồi mới ghi `urldate`.

---

## F. `tools/LENH_DEMO.txt`

Claude đã bổ sung trực tiếp (file do Claude tạo 20/12): mục ThingsBoard, hạn mức, cách gửi lại `*_st`.

---

## G. Tin nhắn báo GVHD (nháp, sửa theo giọng của bạn)

```text
Em chào thầy ạ. Em báo tiến độ ĐA2:
- Hai board v2 đã chạy: node đọc cảm biến nhiệt độ - độ ẩm RS485 (ES35-SW) và một kênh 4-20 mA, gửi qua ESP-NOW tới gateway, gateway gửi MQTT lên máy tính. Node chạy liên tục khoảng 1 ngày không khởi động lại.
- Ngoài dashboard Node-RED, em đưa thêm dữ liệu lên ThingsBoard Cloud (gói miễn phí) qua Node-RED, firmware giữ nguyên. Dashboard có đồng hồ 4-20 mA với vùng màu theo ngưỡng đứt dây/quá dải của firmware và bảng cảnh báo.
Em xin hỏi thầy: báo cáo nên giữ Node-RED là giao diện chính và ThingsBoard là phần mở rộng, hay thầy muốn em chuyển hẳn sang ThingsBoard (khi đó firmware sẽ gửi thẳng lên ThingsBoard, không cần máy tính trung gian)?
Em cảm ơn thầy ạ.
```

---

## H. Ảnh cần chụp cho Chương 7

| File (đặt trong `70_VIET_BAO_CAO/figures/`) | Nội dung |
|---|---|
| `dashboard_thingsboard.png` | Toàn bộ dashboard FIOC lúc bình thường (sau khi chỉnh trục HUM, bỏ AI2 khỏi đồ thị AI) |
| `thingsboard_alarm_ai1.png` | Lúc rút dây AI1: bảng trạng thái `AI1_st = OPEN_WIRE` và alarm Major Active |
| `thingsboard_latest_telemetry.png` (tùy chọn) | Tab Latest telemetry của `fioc-node01` |

Trước khi chụp: không để lộ access token. Thu gọn menu trái (nút ☰) để ảnh rộng hơn và không có tên tài khoản ở góc dưới.
