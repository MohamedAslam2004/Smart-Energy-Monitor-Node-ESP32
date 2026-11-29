#pragma once
#include<stdbool.h>
#include "esp_err.h"

/**
 * Initialize Wi-Fi and connect to the configured access point.
 */
esp_err_t wifi_manager_init(void);

/**
 * Returns true when Wi-Fi has obtained an IP address.
 */
bool wifi_manager_is_connected(void);