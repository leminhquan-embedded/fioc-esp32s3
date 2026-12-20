/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   14/12/2026
 * @brief:  W5500 (module Lite) qua SPI: cài driver esp_eth của ESP-IDF, chưa gắn vào TCP/IP
 ******************************************************************************
**/

#include "eth_w5500.h"

#include "esp_check.h"
#include "esp_eth.h"
#include "esp_mac.h"

#include "io_cfg.h"

static const char* TAG = "eth_w5500";

/* SPI 16 MHz và địa chỉ PHY 1: giá trị mặc định của ví dụ examples/ethernet/basic trong ESP-IDF 5.5.3.
 * Chân 4/5/6/10 đi qua GPIO matrix (docs/PINMAP_V2.md mục 3 dòng 7), chưa thử mức cao hơn. */
#define ETH_SPI_CLOCK_HZ                (16 * 1000 * 1000)
#define ETH_PHY_ADDR                    (1)
#define ETH_POLL_MS_NO_INT              (10)

esp_err_t eth_w5500_init(esp_eth_handle_t* out) {
    if (!io_spi_bus_ready()) {
        return ESP_ERR_INVALID_STATE;
    }

    spi_device_interface_config_t devcfg = {
        .mode = 0,
        .clock_speed_hz = ETH_SPI_CLOCK_HZ,
        .queue_size = 20,
        .spics_io_num = ETH_CS_IO_PIN,
    };

    eth_w5500_config_t w5500_cfg = ETH_W5500_DEFAULT_CONFIG(IO_ETH_SPI_HOST, &devcfg);
    w5500_cfg.int_gpio_num = ETH_INT_IO_PIN;
    /* không nối INT thì driver tự hỏi vòng */
    w5500_cfg.poll_period_ms = (ETH_INT_IO_PIN == GPIO_NUM_NC) ? ETH_POLL_MS_NO_INT : 0;

    eth_mac_config_t mac_cfg = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy_cfg = ETH_PHY_DEFAULT_CONFIG();
    phy_cfg.phy_addr = ETH_PHY_ADDR;
    /* mặc định của IDF là GPIO5, trên board v2 GPIO5 là SCK: bắt buộc đặt lại */
    phy_cfg.reset_gpio_num = ETH_RST_IO_PIN;

    esp_eth_mac_t* mac = esp_eth_mac_new_w5500(&w5500_cfg, &mac_cfg);
    esp_eth_phy_t* phy = esp_eth_phy_new_w5500(&phy_cfg);
    if (mac == NULL || phy == NULL) {
        ESP_LOGE(TAG, "tạo MAC / PHY W5500 lỗi");
        return ESP_FAIL;
    }

    esp_eth_config_t eth_cfg = ETH_DEFAULT_CONFIG(mac, phy);
    esp_eth_handle_t h = NULL;
    esp_err_t err = esp_eth_driver_install(&eth_cfg, &h);
    if (err != ESP_OK) {
        /* thường là W5500 không trả lời qua SPI: module chưa cắm, sai dây, chưa có nguồn */
        ESP_LOGE(TAG, "cài driver W5500 lỗi: %s", esp_err_to_name(err));
        mac->del(mac);
        phy->del(phy);
        return err;
    }

    uint8_t mac_addr[6];
    ESP_RETURN_ON_ERROR(esp_read_mac(mac_addr, ESP_MAC_ETH), TAG, "đọc MAC eFuse");
    ESP_RETURN_ON_ERROR(esp_eth_ioctl(h, ETH_CMD_S_MAC_ADDR, mac_addr), TAG, "đặt MAC");

    ESP_LOGI(TAG, "W5500 OK, MAC %02X:%02X:%02X:%02X:%02X:%02X", mac_addr[0], mac_addr[1], mac_addr[2],
             mac_addr[3], mac_addr[4], mac_addr[5]);
    *out = h;
    return ESP_OK;
}
