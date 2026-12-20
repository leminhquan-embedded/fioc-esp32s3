/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  task fio: nhịp 10 ms quét DI / DO (FSM, failsafe) và một bước đọc AI (ADS1115)
 ******************************************************************************
**/

#ifndef __TASK_FIO_H__
#define __TASK_FIO_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

extern void task_fio_handler(void* argv);

/* thống kê chu kỳ (µs) để đo jitter: chu kỳ lớn nhất, thời gian xử lý lớn nhất, số lần trễ nhịp */
extern void task_fio_stats(uint32_t* period_max_us, uint32_t* busy_max_us, uint32_t* overruns);
extern void task_fio_stats_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __TASK_FIO_H__ */
