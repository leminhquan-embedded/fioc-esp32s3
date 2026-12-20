/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  chống dội đơn giản cho ngõ vào số: đổi trạng thái chỉ được công nhận khi đủ N mẫu liên tiếp
 ******************************************************************************
**/

#ifndef __DEBOUNCE_H__
#define __DEBOUNCE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/* thư viện thuần C: không include header nào của ESP-IDF (docs/ARCHITECTURE.md mục 4) */

typedef struct {
    bool primed;                /* đã có mẫu đầu tiên? Mẫu đầu được công nhận ngay, không tính là "đổi" */
    bool confirmed;             /* giá trị đã được công nhận */
    bool candidate;             /* giá trị khác confirmed đang chờ đủ mẫu */
    uint8_t count;              /* số mẫu liên tiếp của candidate */
    uint8_t need;               /* số mẫu cần (>= 1) */
} debounce_t;

/* need = số mẫu liên tiếp giống nhau để công nhận một lần đổi (1 = không chống dội) */
extern void debounce_init(debounce_t* d, uint8_t need);

/* đưa một mẫu mới. Trả true đúng lần giá trị công nhận vừa đổi. */
extern bool debounce_update(debounce_t* d, bool raw);

/* ép giá trị công nhận (khi chính firmware vừa ghi ra chân, không phải tín hiệu từ ngoài).
 * Trả true nếu giá trị khác giá trị đang công nhận. */
extern bool debounce_force(debounce_t* d, bool value);

extern bool debounce_value(const debounce_t* d);

#ifdef __cplusplus
}
#endif

#endif /* __DEBOUNCE_H__ */
