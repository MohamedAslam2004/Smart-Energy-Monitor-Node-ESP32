idf_component_register(
    SRCS
        "main.c"
        "power_cal.c"
        "energy_storage.c"
        "lcd2004.c"
        "measurement.c"
        "wifi_manager.c"
        "firebase_auth.c"
        "firebase_db.c"

    INCLUDE_DIRS
        "."

    REQUIRES
        esp_adc
        esp_timer
        nvs_flash
        esp_driver_i2c
        esp_wifi
        esp_event
        esp_netif
        esp_http_client
        mbedtls
        espressif__cjson
        esp_driver_gpio
)
