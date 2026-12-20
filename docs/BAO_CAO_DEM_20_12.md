# Báo cáo phiên đêm 20/12/2026 (Claude, đọc sáng nay)

File tạm, đọc xong thì xóa. Phần nào lâu dài đã nằm ở `THINGSBOARD_SETUP.md`.

## 1. Đã làm

| Việc | Kết quả |
|---|---|
| Viết `docs/THINGSBOARD_SETUP.md` | Xong. Hiện trạng, code flow, hạn mức đo thật, alarm rule, dashboard, lỗi hai broker, việc còn lại |
| Viết `docs/DRAFT_CAP_NHAT_THINGSBOARD.md` | Xong. Bản nháp để bạn tự áp vào `BRINGUP_V2.md`, `README.md`, `ARCHITECTURE.md`, `SO_SANH_...md`, báo cáo ch05/ch06/ch07 + bib, tin nhắn báo thầy, danh sách ảnh cần chụp. Chưa áp vào file nào |
| Bổ sung `tools/LENH_DEMO.txt` | Thêm mục 5b ThingsBoard (link, gửi lại `*_st`, demo alarm, hạn mức) |
| Ghi nhớ cho phiên sau | Một ghi chú về cầu ThingsBoard trong bộ nhớ của Claude |

Không sửa mã nguồn firmware, không sửa tài liệu cũ, không đụng Node-RED. Sau đó có sửa thêm `THINGSBOARD_SETUP.md` (mục 5.1, 6) và thao tác trên ThingsBoard, xem mục 2.

## 2. Đã làm trên ThingsBoard (Claude in Chrome, 20/12 khoảng 04:00–04:30)

Bạn "Thử lại" thì extension kết nối được, mình thao tác trên Chrome đã đăng nhập sẵn (tài khoản Le Minh Quan). Không đụng token, không xoá thiết bị, không đổi cài đặt tài khoản, không nhập mật khẩu.

| # | Việc | Kết quả |
|---|---|---|
| 1 | Alarm rule `AI1 lỗi` (Major) trên `fioc-node01`: tạo khi `AI1_st` ≠ `OK`, xoá khi `AI1_st` = `OK` | Đã lưu, thấy trong tab Alarm rules [VERIFIED]. **Chưa thử nổ** (cần rút dây AI1) |
| 2 | Alarm rule `AI2 lỗi` (Warning): `AI2_st` ≠ `OK`, xoá khi = `OK` | Đã lưu. **Đã nổ thật** lúc 04:11:56, hiện Active Unacknowledged trong bảng Alarms của dashboard vì `AI2_st` = `OPEN_WIRE` [VERIFIED] |
| 3 | Dashboard `FIOC`: bỏ series AI2 khỏi đồ thị "Dòng 4–20 mA" | Xong, đã Save [VERIFIED trên màn hình] |
| 4 | Dashboard: trục độ ẩm (axis1) Max 200 → 100 | Xong, đã Save. Thang bên phải giờ là 0–100 |
| 5 | Bấm Deploy Node-RED để gửi lại `*_st` | **Bỏ qua, không cần nữa**: alarm `AI2 lỗi` đã tự nổ nhờ giá trị `AI2_st` có sẵn |
| 6 | Đọc trang API usage | Created alarms 1/200, data point 2,9K/1M, Rule Engine 2,3K/3M; Email/SMS Disabled |

Việc nhỏ chưa làm (tuỳ bạn): đổi tiêu đề đồng hồ AI2 thành "AI2 (chưa nối)", thẻ Humidity hiện 1 số lẻ.

**Một cảnh báo (Warning) có tốn usage không?** Chỉ tốn 1 lượt "Created alarms" (1/200); không tốn data point, không gửi email/SMS. Chi tiết mục 5.1 trong `THINGSBOARD_SETUP.md`.

**Tab Chrome mình mở** (ThingsBoard, trang API usage) vẫn còn, đóng tay được.

## 2b. Bạn tự làm tiếp (đọc cái này trước)

Hướng dẫn từng bước đều ở `docs/THINGSBOARD_SETUP.md`:
- **Mục 5.1**: công thức tính data point/tháng để không tràn (`T ≥ 3,24 × N` giây; N = 3 thì dùng 10 s, N = 4 thì 15 s) và các lưu ý về số alarm.
- **Mục 6.2**: tự tạo một alarm rule mới từng bước (ví dụ `Nhiệt độ cao`), kèm mẹo copy rule và điều kiện theo số.
- **Mục 6.3**: thử alarm AI1 bằng cách rút dây cảm biến DO ~10 s, rồi chụp ảnh `thingsboard_alarm_ai1.png`.

## 3. Việc của bạn (không ai làm thay được)

1. Export flow Node-RED, ghi đè `tools/dashboard/fioc_thingsboard_bridge_flow.json` (`THINGSBOARD_SETUP.md` mục 4.2). File trong repo vẫn là bản cũ 08/12.
2. Gửi tin nhắn báo thầy Trường (bản nháp mục G), hỏi giữ Node-RED làm chính hay chuyển hẳn sang ThingsBoard.
3. Sau khi thầy trả lời, áp phần báo cáo trong bản nháp (mục E).
4. Tìm datasheet ES-DO-WT-01 (dải đo ứng với 4–20 mA) để đổi AI1 sang đơn vị thật.

## 4. Lưu ý khi bật lại máy

- Khởi động lại máy thì **service Mosquitto có thể tự bật lại** (nếu lúc dừng bạn chưa đặt Startup type = Manual). Dấu hiệu: board báo đã nối broker mà Node-RED không nhận gì. Kiểm `netstat -ano | findstr :1883 | findstr LISTENING`, chỉ được có một PID (`LENH_DEMO.txt` mục 1).
- Hạn mức Free: flow gửi mỗi 10 s, khoảng 780K data point/tháng nếu treo liên tục. Xem lại trang API usage sau vài ngày.
