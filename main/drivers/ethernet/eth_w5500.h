/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  W5500 (module Lite) qua SPI: cài driver esp_eth của ESP-IDF, chưa gắn vào TCP/IP
 ******************************************************************************
**/

#ifndef __ETH_W5500_H__
#define __ETH_W5500_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_err.h"
#include "esp_eth_driver.h"

/*
 * Bus SPI đã được io_init() khởi tạo. Hàm này thêm W5500 vào bus (CS, INT, RST theo io_cfg.h),
 * cài driver và đặt MAC lấy từ eFuse (ESP_MAC_ETH), vì W5500 không có MAC ghi sẵn.
 * Chưa start: người gọi gắn netif rồi esp_eth_start(). W5500 không trả lời thì trả lỗi.
 */
extern esp_err_t eth_w5500_init(esp_eth_handle_t* out);

#ifdef __cplusplus
}
#endif

#endif /* __ETH_W5500_H__ */
