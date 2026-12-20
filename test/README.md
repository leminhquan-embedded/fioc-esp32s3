# Test thư viện trên PC (T-LIB-1)

Test cho các thư viện không phụ thuộc phần cứng, chạy bằng gcc trên PC; không phải kiểm chứng trên phần cứng.
Viết ngày 09/12/2026; chép vào repo ngày 13/12/2026 (trước đó nằm ở thư mục tạm).

| File | Thư viện | Số kiểm tra | Nội dung |
|---|---|---|---|
| `test_modbus.c` | `main/libraries/modbus_rtu` | 13 `CHECK` | dựng yêu cầu FC03 khớp khung mẫu `01 03 00 00 00 02 C4 0B`; từ chối mã hàm sai, số thanh ghi > 16; phân tích phản hồi đúng; sai ID; không có byte (timeout); quá ngắn; sai độ dài; sai CRC; exception (mã 2); một kiểm tra ép kiểu `int16_t` (không thuộc thư viện) |
| `test_debounce.c` | `main/libraries/debounce` | 15 `CHECK` | mẫu đầu không báo đổi; cần N = 2 mẫu liên tiếp; nhiễu 1 mẫu bị hủy; `debounce_force`; trường hợp N = 1 |
| `test_loop_4_20.c` | `main/libraries/loop_4_20` | 24 `CHECK` | raw ADS1115 (±4,096 V, 100 Ω) ra mA; hiệu chuẩn 2 điểm và từ chối điểm vô lý; NE43 từng vùng và trễ 0,05 mA ở ngưỡng; trung bình trượt (thêm 14/12/2026) |
| `test_do_fsm.c` | `main/libraries/do_fsm` | 34 `CHECK` | OFF khi khởi tạo; bật / tắt; nhiễu 1 mẫu ST không khóa; 2 mẫu lỗi khi ON thì FAULT; FAULT từ chối bật; reset; hở tải chỉ khi bật phát hiện (thêm 14/12/2026) |

Chạy từ thư mục gốc repo (MinGW gcc):

```powershell
gcc -Imain/libraries/modbus_rtu test/test_modbus.c main/libraries/modbus_rtu/modbus_rtu.c -o $env:TEMP\tm.exe; & $env:TEMP\tm.exe
gcc -Imain/libraries/debounce test/test_debounce.c main/libraries/debounce/debounce.c -o $env:TEMP\td.exe; & $env:TEMP\td.exe
gcc -Imain/libraries/loop_4_20 test/test_loop_4_20.c main/libraries/loop_4_20/loop_4_20.c -o $env:TEMP\tl.exe; & $env:TEMP\tl.exe
gcc -Imain/libraries/do_fsm test/test_do_fsm.c main/libraries/do_fsm/do_fsm.c -o $env:TEMP\tf.exe; & $env:TEMP\tf.exe
```

Kết quả 13/12/2026, build lại với mã nguồn hiện tại: `modbus_rtu: tat ca test dat`, `debounce: tat ca test dat`.

Kết quả 14/12/2026 (gcc MinGW, cả bốn file): `loop_4_20: tat ca test dat`, `do_fsm: tat ca test dat`, `modbus_rtu: tat ca test dat`, `debounce: tat ca test dat`.
