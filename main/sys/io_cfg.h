/**
 ******************************************************************************
 * @author: Le Minh Quan
 * @date:   04/12/2026
 * @brief:  gán chân và khởi tạo IO của board FIOC (ĐA2), schematic v2
 ******************************************************************************
**/

#ifndef __IO_CFG_H__
#define __IO_CFG_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "hal/uart_types.h"
#include "esp_err.h"

/*
 * Nguồn: 50_HARDWARE/IEG-ESP32S3-DA2/IEG-ESP32S3/Quan Gateway_v2.pdf (04/12/2026).
 * Bảng kiểm từng chân: docs/PINMAP_V2.md.
 *
 * ĐỔI CHÂN: chỉ sửa khối "1. BẢNG CHÂN". Code nơi khác chỉ dùng tên xxx_IO_PIN.
 * Thêm chân: thêm #define ở khối 1 và một dòng vào IO_PIN_LIST (khối 3).
 * Chân không nối: GPIO_NUM_NC.
 */

/*****************************************************************************
 * 1. BẢNG CHÂN (chỉ sửa ở đây)
 *****************************************************************************/

/* digital input (PC817), mức 0 = ON */
#define DI1_IO_PIN                      (GPIO_NUM_7)
#define DI2_IO_PIN                      (GPIO_NUM_15)

/* digital output (BTS5210G): CTRL mức 1 = bật, ST mức 0 = lỗi */
#define DO1_CTRL_IO_PIN                 (GPIO_NUM_8)
#define DO2_CTRL_IO_PIN                 (GPIO_NUM_17)
#define DO1_ST_IO_PIN                   (GPIO_NUM_18)
#define DO2_ST_IO_PIN                   (GPIO_NUM_16)

/* I2C: ADS1115 */
#define I2C_SDA_IO_PIN                  (GPIO_NUM_11)
#define I2C_SCL_IO_PIN                  (GPIO_NUM_12)
#define ADS_RDY_IO_PIN                  (GPIO_NUM_21)

/* RS485: module tự đổi chiều, không có DE.
 * Đảo TX/RX ngày 18/12/2026: nhãn CM1 trên schematic ngược với module thật (docs/PINMAP_V2.md). */
#define RS485_TX_IO_PIN                 (GPIO_NUM_14)
#define RS485_RX_IO_PIN                 (GPIO_NUM_13)

/* ethernet: module W5500 Lite (SPI) */
#define ETH_CS_IO_PIN                   (GPIO_NUM_4)
#define ETH_SCK_IO_PIN                  (GPIO_NUM_5)
#define ETH_MOSI_IO_PIN                 (GPIO_NUM_6)
#define ETH_MISO_IO_PIN                 (GPIO_NUM_10)
#define ETH_INT_IO_PIN                  (GPIO_NUM_2)
#define ETH_RST_IO_PIN                  (GPIO_NUM_9)

/* LED RGB của DevKit: GPIO38 (DevKitC-1 v1.1) hay GPIO48 (v1.0), chưa biết.
 * Dò bằng lệnh `led 38` / `led 48`, biết rồi thì đặt vào đây. */
#define LED_RGB_IO_PIN                  (GPIO_NUM_48)

/*****************************************************************************
 * 2. NGOẠI VI, ĐỊA CHỈ, CỰC TÍNH
 *****************************************************************************/
#define IO_I2C_PORT                     (I2C_NUM_0)
#define IO_ETH_SPI_HOST                 (SPI2_HOST)
#define IO_RS485_UART                   (UART_NUM_1)

#define I2C_ADDR_ADS1115                (0x48)      /* ADDR nối GND */

#define DI_ON_LEVEL                     (0)         /* opto dẫn kéo collector xuống */
#define DO_CTRL_ON_LEVEL                (1)
#define DO_ST_FAULT_LEVEL               (0)         /* ST open drain, kéo lên 12.4 kΩ */

/*****************************************************************************
 * 3. DANH SÁCH CHÂN (lệnh `pins`, kiểm trùng chân trong io_init)
 *****************************************************************************/
#define IO_PIN_LIST(X)                                                  \
    X(DI1, DI1_IO_PIN)                  X(DI2, DI2_IO_PIN)              \
    X(DO1_CTRL, DO1_CTRL_IO_PIN)        X(DO2_CTRL, DO2_CTRL_IO_PIN)    \
    X(DO1_ST, DO1_ST_IO_PIN)            X(DO2_ST, DO2_ST_IO_PIN)        \
    X(I2C_SDA, I2C_SDA_IO_PIN)          X(I2C_SCL, I2C_SCL_IO_PIN)      \
    X(ADS_RDY, ADS_RDY_IO_PIN)                                          \
    X(RS485_TX, RS485_TX_IO_PIN)        X(RS485_RX, RS485_RX_IO_PIN)    \
    X(ETH_CS, ETH_CS_IO_PIN)            X(ETH_SCK, ETH_SCK_IO_PIN)      \
    X(ETH_MOSI, ETH_MOSI_IO_PIN)        X(ETH_MISO, ETH_MISO_IO_PIN)    \
    X(ETH_INT, ETH_INT_IO_PIN)          X(ETH_RST, ETH_RST_IO_PIN)      \
    X(LED_RGB, LED_RGB_IO_PIN)

/*****************************************************************************
 * 4. KIỂM TRA LÚC BIÊN DỊCH
 *****************************************************************************/
/* Cấm trên DevKit N16R8: GPIO0 (BOOT, strapping), 19/20 (native USB),
 * 26-32 (flash), 33-37 (octal PSRAM), 43/44 (UART0 console). */
#define IO_PIN_ALLOWED(p)                                               \
    ((p) == GPIO_NUM_NC ||                                              \
     ((p) >= 1 && (p) <= 48 && !((p) >= 26 && (p) <= 37) &&            \
      (p) != 19 && (p) != 20 && (p) != 43 && (p) != 44))

#define IO_PIN_ASSERT_(name, pin) \
    _Static_assert(IO_PIN_ALLOWED(pin), "io_cfg.h: GPIO cam dung cho " #name);
IO_PIN_LIST(IO_PIN_ASSERT_)
#undef IO_PIN_ASSERT_

/*****************************************************************************
 * 5. HÀM
 *****************************************************************************/
/* Gọi đầu tiên trong app_main: DO tắt, W5500 giữ reset, khởi tạo bus I2C và SPI.
 * Trả lỗi nếu bảng chân có hai tín hiệu trùng một GPIO (khi đó không đụng chân nào). */
extern esp_err_t io_init(void);

extern i2c_master_bus_handle_t io_i2c_bus(void);
extern bool io_spi_bus_ready(void);

/* in bảng chân ra stdout */
extern void io_pin_table_print(void);

#ifdef __cplusplus
}
#endif

#endif /* __IO_CFG_H__ */
