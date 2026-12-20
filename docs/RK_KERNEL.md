# rk: kernel sự kiện của EPCB, hiểu trước rồi mới chép

Tài liệu này giải thích `rk` (realtime kernel, tác giả GaoDen, bản 1.4) trong firmware mẫu EPCB `iec-esp32-s3-lite` v1.2.1. Hai bản giống hệt nhau: `60_FIRMWARE/iec-esp32-s3-lite/main/rk/` và `INTERN AT EPCB/Du_an_thuc_tap/main/rk/` (đã so bằng `diff -r`). License của repo là MIT.

Mọi nhận xét ở đây đến từ **đọc code**, chưa chạy thử. Các chỗ ghi "lỗi" có nhãn [INFERRED], nghĩa là suy ra từ code và tài liệu FreeRTOS / ESP-IDF, chưa tái hiện trên board.

## 0. Điều kiện để được chép vào fioc

Quyết định D-FW02 (sửa 04/12): fioc **dùng lại rk**, nhưng chỉ chép sau khi thỏa cả 4 điều kiện:

1. Bạn tự trả lời được các câu hỏi ở mục 9 bằng lời của mình (không đọc lại tài liệu này) và ghi câu trả lời vào cuối file.
2. Bạn tự vẽ lại được trên giấy đường đi của một message, từ `task_post_common_msg()` tới `task_free_msg()`.
3. Đã chọn xong các lỗi ở mục 8 sẽ sửa khi chép, kèm lý do cho từng lỗi.
4. Lúc chép: đặt vào `components/rk/`, giữ nguyên header `@author: GaoDen`, chép kèm file `LICENSE` MIT, ghi nguồn và bảng "đã sửa gì" trong `components/rk/README.md`.

Trước khi đủ 4 điều kiện, repo fioc không có dòng code nào của rk.

## 1. rk là gì

rk là một lớp mỏng (khoảng 1000 dòng) nằm trên FreeRTOS. Nó biến mỗi task thành một **hộp thư**: task ngủ chờ thư, có thư thì đọc `signal` rồi `switch` để xử lý, xử lý xong thì trả thư về kho. Task không gọi hàm của nhau, chỉ gửi thư cho nhau. Kiểu tổ chức này thường gọi là active object hoặc event-driven [INFERRED: tên gọi, code không ghi].

rk thêm vào FreeRTOS bốn thứ:

| Thứ | FreeRTOS thuần | rk |
|---|---|---|
| Danh sách task | Gọi `xTaskCreate` rải rác khắp nơi | Một bảng `app_task_table[]` duy nhất (`task_list.cpp`) |
| Dữ liệu giữa các task | Tự tạo queue cho từng cặp task | Mỗi task có sẵn một queue; thư lấy từ kho cấp phát tĩnh |
| Hẹn giờ | `xTimerCreate` + callback tự viết | `timer_set(task, signal, ms, kiểu)`: hết giờ thì task nhận một thư |
| Lỗi nghiêm trọng | `assert` / `abort` | `FATAL(loại, mã)`: in lỗi, lưu 32 lỗi gần nhất vào NVS, rồi reset |

## 2. Bản đồ file

```text
rk_config.h    hằng số: kích thước kho thư, bật/tắt log, macro critical section, typedef ánh xạ sang FreeRTOS
rk_dbg.h       macro in log: RK_LOG, RK_LOGE, RK_LOG_KERNEL...
rk_message.*   3 kho thư tĩnh (pure / common / dynamic), lấy thư, trả thư
rk_task.*      tạo task từ bảng, rào khởi động, gửi thư, nhận thư
rk_timer.*     timer gửi thư, dựa trên FreeRTOS software timer
rk_fsm.*       state machine bằng con trỏ hàm (3 hàm, 21 dòng)
rk_log.*       FATAL: ghi vòng 32 lỗi vào NVS namespace "storage"

phụ thuộc:  rk_task -> rk_message -> rk_log -> rk_dbg -> rk_config
            rk_timer -> rk_task, rk_message
            rk_fsm  -> rk_message
```

## 3. Khởi động (`app.cpp` của mẫu)

```text
app_main()
  io_init(), buzzer, spiffs            phần cứng của app
  rk_init()
    rk_banner()                        in logo và phiên bản
    msg_init()                         nối 3 kho thư thành danh sách liên kết
    timer_init()                       nối kho node timer
    flash_nvs_init(), fatal_log_init() đọc lịch sử FATAL từ NVS
  task_create_table(app_task_table)
    đếm số task tới dòng PTASK_NULL      -> N
    semaphore đếm, giá trị đầu = N       (rào khởi động)
    với mỗi dòng: xQueueCreate(queue_size, 4 byte)  rồi  xTaskCreate(...)
  task_post_pure_msg(TASK_GATEWAY_ID, GW_INIT)   thư đầu tiên kích cả hệ thống
  timer_set(TASK_LIFE_ID, SYS_LIFE_SYSTEM_CHECK, 1000, TIMER_PERIODIC)

mỗi task:
  waiting_active_object_ready()   lấy 1 đơn vị semaphore, rồi cứ 100 ms kiểm một lần
                                  tới khi semaphore về 0 = mọi task đã chạy tới đây
  while (1) { msg = task_rev_msg(ID); switch (msg->signal) {...}; task_free_msg(msg); }
```

Ba điểm cần nhớ:

- `task_id` trong bảng **phải bằng chỉ số dòng**, vì `task_post` dùng `des_task_id` làm chỉ số mảng. Thứ tự `enum` trong `task_list.h` phải khớp thứ tự bảng, và không có chỗ nào kiểm điều này.
- **Mọi task** trong bảng phải gọi `waiting_active_object_ready()`. Chỉ cần một task quên gọi là semaphore không bao giờ về 0, và mọi task khác đứng chờ mãi.
- Task có `queue_size = 0` (ví dụ console) không nhận được thư. Gửi thư tới task đó thì gặp `FATAL("TASK", 0x05)`.

## 4. Message: kho thư tĩnh

```c
typedef struct rk_msg_t {
    uint8_t src_task_id, des_task_id, msg_type, signal;      /* header */
    uint8_t if_src_task_id, if_des_task_id, if_msg_type, if_signal;  /* chưa dùng */
    struct rk_msg_t* next;                                   /* nối danh sách rảnh */
} rk_msg_t;
```

Ba loại thư. Mỗi loại là một **mảng tĩnh** cộng một **danh sách liên kết các ô rảnh**:

| Loại | Nội dung | Số ô (`rk_config.h`) | RAM tĩnh ước tính |
|---|---|---|---|
| pure | Chỉ có signal | 32 | 32 × 12 B = 384 B |
| common | signal + tối đa 64 byte, copy vào ô | 16 | 16 × 80 B ≈ 1.3 KB |
| dynamic | signal + con trỏ tới vùng nhớ `malloc` | 8 | 8 × 20 B = 160 B, cộng heap |

Kích thước ước tính cho ESP32 (con trỏ 4 byte) [INFERRED, tính tay; kiểm bằng `sizeof` khi build].

```text
free_list -> [ô0] -> [ô1] -> [ô2] -> ... -> NULL
lấy thư:  msg = free_list; free_list = msg->next;   (trong spinlock)
trả thư:  msg->next = free_list; free_list = msg;   (trong spinlock)
```

Vòng đời một thư `common`:

1. Task A gọi `task_post_common_msg(B, SIG, &data, n)`.
2. `get_common_msg()` lấy một ô; `set_data_common_msg()` **copy** n byte vào ô (n ≤ 64, vượt thì FATAL).
3. `task_post()` đẩy **con trỏ** ô vào queue của B (queue chỉ chứa con trỏ 4 byte).
4. Task B thức dậy ở `task_rev_msg()`, đọc `get_data_common_msg(msg)`.
5. B gọi `task_free_msg(msg)`: ô quay về kho. Quên gọi thì kho cạn dần rồi FATAL.

Chỗ dễ nhầm: mẫu `task_modbus.cpp` gửi đi **địa chỉ của một buffer tĩnh 8 KB** bên trong thư common, chứ không gửi bản thân dữ liệu. Thư thì đã được copy, nhưng buffer vẫn dùng chung. Nếu task modbus ghi đè buffer trước khi task gateway đọc xong thì dữ liệu sai. Phải tự đảm bảo thứ tự [INFERRED].

## 5. Timer

```text
timer_set(task, sig, ms, type)
  đã có node (task, sig)?  -> chỉ đổi chu kỳ (xTimerChangePeriod), rồi return
  chưa có                  -> lấy node từ kho (16 node), xTimerCreate(... , node, timer_callback)  <- heap
                              xTimerStart, gắn node vào danh sách
FreeRTOS timer daemon (task riêng của FreeRTOS) hết giờ -> timer_callback(handle)
  node = pvTimerGetTimerID(handle)
  lấy một thư pure, signal = sig, task_post(task, msg)
  nếu ONE_SHOT -> timer_remove(task, sig): gỡ node, xTimerDelete, trả node về kho
```

Một cặp (task, signal) chỉ có một timer. Muốn dừng timer thì gọi `timer_remove`.

## 6. FSM

```c
typedef void (*fsm_state_handler)(rk_msg_t*);
typedef struct { fsm_state_handler state; } fsm_t;
fsm_dispatch(&fsm, msg);        /* gọi hàm của trạng thái hiện tại */
fsm_trans(&fsm, state_moi);     /* đổi trạng thái = đổi con trỏ hàm */
```

- Mỗi trạng thái là một hàm nhận thư. Không có hành động vào / ra trạng thái (entry / exit) và không có trạng thái lồng nhau.
- Mẫu iec **không dùng** FSM ở đâu cả (`grep fsm_` trong `app/` không ra kết quả).
- Với fioc, FSM hợp cho DO (OFF / ON / FAULT) và cho kết nối mạng.

## 7. FATAL và log

```c
#define FATAL(msg, code)  do { in lỗi; fatal_log_dbg(msg, code); esp_restart(); } while (0)
```

`fatal_log_dbg` làm các việc sau:

1. Ghi vào vòng 32 phần tử (mỗi phần tử 130 B: chuỗi 128 B, mã lỗi, task id).
2. Ghi lại **toàn bộ** mảng, khoảng 4.2 KB, vào NVS namespace `"storage"` kèm `index` và `count`.
3. Reset chip.

Muốn xem lại lịch sử lỗi thì gọi `fatal_log_dump()`.

Kho thư hoặc kho timer cạn thì FATAL, tức là reset chứ không chờ. Vì vậy kích thước kho phải đủ lớn, và nên in các bộ đếm `*_used_max` để đo mức dùng thật.

## 8. Điểm yếu tìm thấy khi đọc code

| # | Chỗ | Vấn đề | Mức | Đề xuất khi chép |
|---|---|---|---|---|
| 1 | `rk_message.c`, `get_*_req()` | Kho cạn thì gọi `FATAL` **ngay trong spinlock** (ngắt đang tắt). FATAL lại in log, ghi NVS (flash) rồi reset. Ghi flash trong critical section trên ESP32 dễ gây crash trước khi lưu được log [INFERRED] | Cao | Thoát spinlock trước, rồi mới FATAL |
| 2 | `rk_log.c`, `fatal_log_init()` | `nvs_get_u32(..., (uint32_t*)&rk_log_fatal_index)` trong khi biến là `uint16_t`: ghi 4 byte vào biến 2 byte, đè lên biến nằm cạnh [INFERRED] | Cao | Đọc vào biến `uint32_t` tạm rồi gán |
| 3 | `rk_log.c`, `fatal_log_init()` | `return` sớm (lần boot đầu, NVS chưa có khóa) mà không `nvs_close` | Thấp | Đóng handle ở mọi nhánh |
| 4 | `rk_timer.c`, `timer_callback()` | Callback chạy trong task timer daemon của FreeRTOS. Bên trong lại gọi `task_post` (chờ `portMAX_DELAY` nếu queue đầy) và `xTimerDelete(..., 100 ms)`. Tài liệu FreeRTOS cấm block trong callback của timer; queue đầy sẽ làm đứng **mọi** timer [INFERRED] | Cao | Dùng `xQueueSend(..., 0)`, đầy thì đếm lỗi; xóa timer với block time 0 |
| 5 | `rk_timer.c` | Duyệt danh sách node **ngoài** spinlock (`current_node->next`); `free_timer_node` gọi ngoài khóa. Hai task cùng `timer_set` / `timer_remove` có thể làm hỏng danh sách [INFERRED] | Trung bình | Giữ khóa suốt lúc duyệt, hoặc chỉ cho một task quản timer |
| 6 | `rk_timer.c`, `timer_set()` | `xTimerCreate` cấp phát từ heap mỗi lần tạo timer mới, nên timer không "tĩnh" như kho thư | Thấp | `xTimerCreateStatic` với bộ đệm nằm trong node |
| 7 | `rk_message.c`, dynamic | Bản `_isr` gọi `pvPortMalloc` trong ngắt (không được phép). `free_dynamic_msg` gọi `vPortFree` bên trong spinlock [INFERRED] | Trung bình | fioc không dùng thư dynamic (mọi dữ liệu ≤ 64 B, hoặc dùng buffer tĩnh có chủ) |
| 8 | `rk_task.c`, `task_create_table()` | Không kiểm `task_id == chỉ số dòng` | Trung bình | Thêm kiểm tra lúc tạo, sai thì FATAL |
| 9 | `rk_task.c`, `task_post()` | Queue đầy thì task gửi **đứng chờ mãi**. Hai task gửi cho nhau khi cả hai queue đầy thì deadlock | Trung bình | Timeout ngắn + đếm lỗi, hoặc định cỡ queue và ghi lý do |
| 10 | `waiting_active_object_ready()` | Chờ bận, kiểm mỗi 100 ms; một task quên gọi thì treo toàn hệ thống | Thấp | Giữ nguyên, ghi rõ quy tắc trong `task_list.h` |
| 11 | `get_current_task_id()` | Duyệt tuyến tính mỗi lần gửi thư; gọi trong ngắt trả về task bị ngắt chứ không phải "ISR" | Thấp | Giữ nguyên |
| 12 | `rk_log.c` | Dùng chung namespace NVS `"storage"` với app | Thấp | Đổi thành namespace riêng `"rk"` |
| 13 | `fatal_log_dump()` | In theo thứ tự mảng, không theo thứ tự thời gian của vòng | Thấp | In từ `index` trở đi |

## 9. Câu hỏi tự kiểm (trả lời bằng lời của bạn, ghi vào cuối file)

1. Vì sao queue của mỗi task chỉ chứa **con trỏ** 4 byte mà không chứa cả thư? Lợi gì, và đánh đổi gì?
2. Một thư common đi qua những hàm nào, theo thứ tự nào? Ai phải trả thư về kho? Quên trả thì chuyện gì xảy ra, và sau bao lâu?
3. Vì sao lấy / trả thư phải nằm trong spinlock? Bỏ khóa đi thì hai task có thể làm hỏng danh sách rảnh như thế nào (vẽ ra)?
4. `waiting_active_object_ready()` giải quyết vấn đề gì? Không có nó thì thư `GW_INIT` gửi lúc khởi động có thể bị mất hoặc sai ở đâu?
5. Thêm một task mới thì phải sửa những chỗ nào? Đổi thứ tự hai dòng trong bảng mà không đổi `enum` thì chuyện gì xảy ra?
6. `timer_set(TASK_FIO_ID, FIO_AI_SCAN, 100, TIMER_PERIODIC)`: thư `FIO_AI_SCAN` được tạo ra ở task nào? Nếu task fio bận 300 ms thì có bao nhiêu thư chờ trong queue, và lấy từ kho nào?
7. Vì sao lỗi #4 ở mục 8 có thể làm **mọi** timer trong hệ thống ngừng chạy, chứ không chỉ một timer?
8. Khác nhau giữa thư pure, common và dynamic. Vì sao fioc nên bỏ dynamic?
9. FSM của rk thiếu entry / exit. Với DO (OFF / ON / FAULT), bạn đặt việc "kéo IN = 0 khi vào FAULT" ở đâu?
10. So rk với cách dùng FreeRTOS trực tiếp (task + queue + `vTaskDelayUntil`): với vòng đọc AI 100 ms cần jitter thấp, cách nào cho jitter nhỏ hơn, và vì sao?

## 10. rk trong fioc (dự kiến, sau khi chép)

- Thư mục `components/rk/`; kích thước kho đặt lại trong `rk_config.h` theo đo `*_used_max`.
- Dùng: bảng task, thư pure / common, timer, FSM, FATAL.
- Không dùng: thư dynamic.
- Ngoại lệ có chủ đích: vòng đọc AI cần đều chu kỳ. Nếu đo thấy timer qua thư gây jitter lớn, thì chu kỳ AI chạy bằng `vTaskDelayUntil` hoặc ngắt RDY ngay trong task fio. Ngoại lệ này phải ghi lý do trong `ARCHITECTURE.md`.

## Câu trả lời của bạn

(trống)
