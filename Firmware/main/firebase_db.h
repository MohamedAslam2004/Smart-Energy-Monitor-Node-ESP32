
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

/* Live energy measurement and protection data */
typedef struct {
    float voltage;
    float current;
    float real_power;
    float apparent_power;
    float power_factor;
    float frequency;
    float energy_kwh;

    bool load_on;

    /* Relay protection */
    bool relay_state;
    bool overcurrent_trip;
    float trip_current;
    float overcurrent_limit;

    uint32_t uptime_ms;

} firebase_live_data_t;

/* Initialize Firebase database module */
esp_err_t firebase_db_init(void);

/* Upload live measurements and protection status */
esp_err_t firebase_db_write_live(
    const firebase_live_data_t *data
);
