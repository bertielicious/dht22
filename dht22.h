#pragma once

#include "esp_err.h"
#include "driver/gpio.h"

typedef struct {
    float temperature;
    float humidity;
} dht22_reading_t;

esp_err_t dht22_init(gpio_num_t pin);
esp_err_t dht22_read(dht22_reading_t *out);