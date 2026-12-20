/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   09/12/2026
 * @brief:  chống dội đơn giản cho ngõ vào số: đổi trạng thái chỉ được công nhận khi đủ N mẫu liên tiếp
 ******************************************************************************
**/

#include "debounce.h"

void debounce_init(debounce_t* d, uint8_t need) {
    d->primed = false;
    d->confirmed = false;
    d->candidate = false;
    d->count = 0;
    d->need = (need == 0) ? 1 : need;
}

bool debounce_update(debounce_t* d, bool raw) {
    if (!d->primed) {
        d->primed = true;
        d->confirmed = raw;
        d->count = 0;
        return false;
    }

    if (raw == d->confirmed) {
        d->count = 0;                       /* về lại giá trị cũ: hủy lần đổi đang chờ */
        return false;
    }

    /* raw khác giá trị công nhận: đếm số mẫu liên tiếp giống nhau */
    if (d->count == 0 || raw != d->candidate) {
        d->candidate = raw;
        d->count = 1;
    }
    else {
        d->count++;
    }

    if (d->count >= d->need) {
        d->confirmed = raw;
        d->count = 0;
        return true;
    }
    return false;
}

bool debounce_force(debounce_t* d, bool value) {
    bool changed = d->primed && (d->confirmed != value);
    d->primed = true;
    d->confirmed = value;
    d->count = 0;
    return changed;
}

bool debounce_value(const debounce_t* d) {
    return d->confirmed;
}
