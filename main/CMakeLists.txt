# Một component main, chia thư mục theo tầng (docs/ARCHITECTURE.md mục 4, docs/CODE_MAP.md).
# File mới phải thêm tay vào SRCS (và INCLUDE_DIRS nếu là thư mục mới).
idf_component_register(
    SRCS
        # sys: cấu hình chân và hệ thống
        "sys/io_cfg.c"
        "sys/sys_cfg.c"

        # drivers: mỗi IC / ngoại vi một thư mục, chỉ chạm phần cứng
        "drivers/digital_in/digital_in.c"
        "drivers/bts5210/bts5210.c"
        "drivers/rs485/rs485.c"
        "drivers/led_rgb/led_rgb.c"
        "drivers/ads1115/ads1115.c"
        "drivers/ethernet/eth_w5500.c"

        # libraries: logic thuần C, không include ESP-IDF, chạy được trên PC
        "libraries/modbus_rtu/modbus_rtu.c"
        "libraries/debounce/debounce.c"
        "libraries/loop_4_20/loop_4_20.c"
        "libraries/do_fsm/do_fsm.c"

        # app: khởi động và các task (mỏng, chỉ điều phối)
        "app/app.c"
        "app/task_list.c"
        "app/task_fio.c"
        "app/task_life.c"
        "app/task_console.c"
        "app/task_cloud.c"
        "app/task_node.c"

        # app: các module logic mà task gọi
        "app/app_cfg.c"
        "app/app_wifi.c"
        "app/app_mqtt.c"
        "app/app_espnow.c"
        "app/app_modbus.c"
        "app/app_fio.c"
        "app/app_fio_ai.c"
        "app/app_fio_json.c"
        "app/app_net.c"
        "app/app_time.c"
        "app/app_cmd.c"
        "app/app_node.c"

        # app: lệnh console, mỗi nhóm một file
        "app/shell.c"
        "app/shell_io.c"
        "app/shell_fio.c"
        "app/shell_net.c"
        "app/shell_node.c"

    INCLUDE_DIRS
        "sys"
        "drivers/digital_in"
        "drivers/bts5210"
        "drivers/rs485"
        "drivers/led_rgb"
        "drivers/ads1115"
        "drivers/ethernet"
        "libraries/modbus_rtu"
        "libraries/debounce"
        "libraries/loop_4_20"
        "libraries/do_fsm"
        "app"

    REQUIRES
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_spi
        esp_driver_uart
        esp_driver_rmt
        console
        nvs_flash
        esp_timer
        esp_app_format
        spi_flash
        esp_wifi
        esp_eth
        esp_netif
        esp_event
        mqtt
        json
)
