# So sánh Node-RED và ThingsBoard cho dashboard FIOC

Viết 07/12/2026 để quyết có chuyển dashboard sang ThingsBoard hay không. Nhãn: `[VERIFIED]` = đã đọc trang chính thức ngày 07/12/2026 (nguồn ghi kèm) hoặc đã chạy trên máy này; `[UNKNOWN]` = chưa kiểm; `[ASSUMPTION]` = ước lượng của mình; `[RECOMMENDATION]` = đề xuất.

## 1. Kết luận ngắn

- **Node-RED + Mosquitto đã chạy được** trên máy này với thiết bị giả (xem `docs/DASHBOARD_SETUP.md` mục 0). Dùng cho buổi demo trước 10/12 là phương án ít rủi ro nhất [RECOMMENDATION].
- **Không thể "đem code về" ThingsBoard.** Flow Node-RED là JSON của Node-RED; ThingsBoard dựng dashboard bằng widget trên giao diện web, nên phần hiển thị phải làm lại. Phần **dùng lại được**: mô hình dữ liệu (`v`, `st`, `seq`, `t`, `tv`), danh sách mã lỗi, quy ước màu cảnh báo, thiết bị giả (đổi đích publish), cách đo thử, ảnh mẫu.
- **Đổi sang ThingsBoard là đổi kế hoạch**: báo cáo 50% và `ARCHITECTURE.md` đang ghi dashboard Node-RED trên laptop, topic `fioc/<id>/...`. Nên hỏi GVHD trước khi đổi [RECOMMENDATION].
- Nếu muốn ThingsBoard vì lý do "nền tảng IoT thật" hoặc lưu lịch sử lâu dài, cách ít tốn công nhất là **lai**: giữ firmware và topic hiện tại, để Node-RED chuyển tiếp telemetry sang ThingsBoard (mục 5). Chưa làm, chưa thử.

## 2. Những điều đã kiểm

| Điều | Kết quả | Nguồn |
|---|---|---|
| Thiết bị nói MQTT với ThingsBoard thế nào | Access token đặt vào **username** MQTT, password để trống. Cổng 1883 (không mã hóa) và 8883 (TLS) [VERIFIED] | thingsboard.io/docs/reference/mqtt-api/ |
| Topic mặc định | Telemetry `v1/devices/me/telemetry`; attribute `v1/devices/me/attributes`; RPC từ server `v1/devices/me/rpc/request/+`; trả lời `v1/devices/me/rpc/response/$id`. Có dạng ngắn `v2/t`, `v2/a`, `v2/r/req/+`, `v2/r/res/$id`. Telemetry là object phẳng key-value, ví dụ `{"temperature": 25}` [VERIFIED] | cùng trang |
| Cài Community Edition trên Windows | Qua **Docker (Windows)**, trang ghi "Recommended". Trang không nêu cài native trên Windows [VERIFIED] | thingsboard.io/docs/user-guide/install/installation-options/ |
| Giấy phép | Trang ghi: từ v4.4 ThingsBoard "source-available" (không còn mô tả là mã nguồn mở thuần) và có chương trình Community Grant để giữ bản triển khai hiện có miễn phí. Mình **chưa đọc điều khoản cụ thể** nên chưa kết luận được điều kiện dùng miễn phí cho đồ án [VERIFIED một phần, điều khoản = UNKNOWN] | cùng trang |
| Yêu cầu phần cứng, Java, cơ sở dữ liệu | Trang không nêu [UNKNOWN] | cùng trang |
| ThingsBoard Cloud, gói Free | 0 USD, 5 thiết bị, 5 asset, **1 triệu data point mỗi tháng**, không hạn thời gian, không cần thẻ. Gói trả phí thấp nhất 49 USD/tháng [VERIFIED] | thingsboard.io/pricing/ |
| Nối ThingsBoard với broker MQTT có sẵn | ThingsBoard **IoT Gateway** có MQTT connector: subscribe topic trên broker ngoài (có wildcard), ánh xạ JSON sang telemetry/attribute bằng JSON-path, và publish ngược (attribute, RPC) về broker. Chạy bằng Docker (Linux/Windows), pip, deb… [VERIFIED]. Trang không nêu giấy phép / giá của Gateway [UNKNOWN] | thingsboard.io/docs/iot-gateway/config/mqtt/ |
| Node-RED + Dashboard 2.0 trên máy này | Đã chạy thử với thiết bị giả (Node-RED 5.0.10, Dashboard 1.38.0, Mosquitto 2.1.4) [VERIFIED trên máy] | `docs/DASHBOARD_SETUP.md` mục 0 |

## 3. Đối chiếu theo từng yêu cầu của dashboard FIOC

| Yêu cầu | Node-RED (đã làm) | ThingsBoard |
|---|---|---|
| Nhận topic `fioc/dev01/{data,status,event,ack}` hiện tại | Trực tiếp, qua Mosquitto | Không trực tiếp. Cần IoT Gateway hoặc Node-RED chuyển tiếp; hoặc firmware publish topic `v1/devices/me/...` với access token (phải sửa `ARCHITECTURE.md` mục 7.5 và `task_cloud`) |
| Hai đồng hồ AI, đổi màu khi `st` khác `OK` | Xong | Có widget đồng hồ; đổi màu theo trường `st` cần cấu hình widget hoặc cảnh báo [UNKNOWN: chưa thử] |
| Đồ thị AI1, AI2 | Xong, giữ 5 phút trong bộ nhớ | Có widget đồ thị, lịch sử lưu trong cơ sở dữ liệu của nền tảng [UNKNOWN: chưa thử] |
| Online/offline, LWT | `status` retained + LWT của broker | ThingsBoard có trạng thái hoạt động riêng của thiết bị [UNKNOWN: chưa đọc cơ chế]; không tự dùng `status` của mình |
| Tuổi dữ liệu, `seq` | Xong (tính ở Node-RED) | Phải tự làm bằng widget/biểu thức [UNKNOWN] |
| Điều khiển DO, ack | `cmd`/`ack` đúng `ARCHITECTURE.md` 7.5, đã chạy với thiết bị giả | Mô hình RPC khác (`rpc/request`, `rpc/response`), không có `ack` dạng `{"id","result","reason"}` sẵn; phải đổi định dạng hoặc ánh xạ |
| Nhật ký sự kiện | Xong (30 dòng gần nhất) | Dùng widget bảng/alarm [UNKNOWN] |
| Chạy trên laptop, không cần Internet | Có | Bản tự cài (Docker) có; **Cloud Free thì cần Internet**, board phải ra Internet từ mạng lab |

## 4. Chi phí và rủi ro khi chuyển

- **Công cài:** thêm Docker Desktop (cho Windows), ThingsBoard và cơ sở dữ liệu của nó. Dung lượng và RAM [UNKNOWN: tài liệu cài đặt không nêu số; cần xem trang hướng dẫn Docker rồi hỏi bạn trước khi cài].
- **Công làm lại:** dựng lại dashboard bằng widget, tạo thiết bị và token, viết lại phần đáp lệnh (RPC). Mình ước vài ngày cho người chưa quen [ASSUMPTION], so với Node-RED đã xong.
- **Giới hạn Cloud Free:** 1 triệu data point/tháng. Thiết bị giả gửi 6 điểm mỗi giây; nếu mỗi giá trị đếm là một data point [UNKNOWN: chưa đọc cách tính] thì chạy liên tục sẽ vượt hạn mức trong chưa đầy 3 ngày. Demo vài giờ thì không sao.
- **Giấy phép:** cần đọc điều khoản của bản bạn chọn trước khi ghi vào báo cáo.
- **Rủi ro kế hoạch:** firmware ĐA2 mới ở mốc M0', còn `task_cloud` ở M3. Đổi topic/định dạng bây giờ kéo theo sửa thiết kế firmware.
- **Lợi thế thật của ThingsBoard** (theo tài liệu và hiểu biết chung, chưa thử): quản lý nhiều thiết bị, lưu lịch sử, cảnh báo và phân quyền người dùng có sẵn. Đồ án chỉ cần 1 thiết bị và dashboard theo dõi, nên các tính năng này chưa cần [ASSUMPTION].

## 5. Phương án lai (nếu vẫn muốn ThingsBoard)

Giữ nguyên firmware, Mosquitto, topic `fioc/<id>/...` và dashboard Node-RED. Thêm một nhánh trong Node-RED: đọc `fioc/dev01/data`, làm phẳng thành `{"AI1":12.4,"AI1_st":"OK",...}` rồi publish vào `v1/devices/me/telemetry` của ThingsBoard, đăng nhập bằng access token của thiết bị. Tên trường làm phẳng như trên là đề xuất của mình, chưa thử [RECOMMENDATION]. Chiều lệnh (RPC → `cmd`) làm sau. Lợi: không sửa firmware, không mất dashboard đang chạy, ThingsBoard chỉ là một nơi xem thêm / lưu lịch sử. Hại: có hai nơi hiển thị, thêm một thành phần để lỗi.

## 6. Đề xuất các bước

1. **Trước 10/12:** demo bằng Node-RED (đã chạy). Chụp ảnh đưa vào Chương 7.
2. Hỏi GVHD: dashboard bắt buộc là Node-RED hay chấp nhận nền tảng khác? Có yêu cầu lưu lịch sử dài hạn không?
3. Nếu GVHD cho phép và bạn vẫn muốn ThingsBoard: thử **ThingsBoard Cloud Free** trước (không cần cài gì lên laptop, nhưng cần Internet), chỉ làm nhánh lai ở mục 5 với thiết bị giả. Cài bản tự chạy bằng Docker chỉ sau khi bạn đồng ý từng gói (mình sẽ nêu tên, nguồn, dung lượng như lần trước).
4. Chỉ sửa `ARCHITECTURE.md` mục 7.5 khi đã quyết đổi topic của firmware.
