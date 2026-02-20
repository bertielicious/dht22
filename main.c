#include "dht22.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/gpio.h"

#define TAG "DHT22"

static gpio_num_t dht_pin;

#define DHT22_START_LOW_US     1000
#define DHT22_START_RELEASE_US 30

static inline int wait_for_level(int level, uint32_t timeout_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(dht_pin) != level) {
        if ((esp_timer_get_time() - start) > timeout_us) {
            return -1;
        }
    }
    return 0;
}

esp_err_t dht22_init(gpio_num_t pin)
{
    dht_pin = pin;

    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    return gpio_config(&cfg);
}

esp_err_t dht22_read(dht22_reading_t *out)
{
    uint8_t data[5] = {0};

    // Start signal
    gpio_set_direction(dht_pin, GPIO_MODE_OUTPUT_OD);
    gpio_set_level(dht_pin, 0);
    esp_rom_delay_us(DHT22_START_LOW_US);

    gpio_set_level(dht_pin, 1);
    esp_rom_delay_us(DHT22_START_RELEASE_US);

    gpio_set_direction(dht_pin, GPIO_MODE_INPUT);

    // Sensor response
    if (wait_for_level(0, 100) < 0) return ESP_ERR_TIMEOUT;
    if (wait_for_level(1, 100) < 0) return ESP_ERR_TIMEOUT;
    if (wait_for_level(0, 100) < 0) return ESP_ERR_TIMEOUT;

    // Read 40 bits
    for (int bit = 0; bit < 40; bit++) {
        // Wait for high pulse
        if (wait_for_level(1, 70) < 0) return ESP_ERR_TIMEOUT;

        int64_t start = esp_timer_get_time();

        // Wait for low pulse
        if (wait_for_level(0, 100) < 0) return ESP_ERR_TIMEOUT;

        int64_t duration = esp_timer_get_time() - start;

        // >50us = 1, <50us = 0
        int byte = bit / 8;
        data[byte] <<= 1;
        if (duration > 50) {
            data[byte] |= 1;
        }
    }

    // Checksum
    uint8_t sum = data[0] + data[1] + data[2] + data[3];
    if (sum != data[4]) {
        ESP_LOGE(TAG, "Checksum error");
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t rh = (data[0] << 8) | data[1];
    uint16_t tp = (data[2] << 8) | data[3];

    out->humidity = rh / 10.0f;
    out->temperature = (tp & 0x8000) ? -(tp & 0x7FFF) / 10.0f : tp / 10.0f;

    return ESP_OK;
}

#include <stdio.h>
#include "dht22.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DHT_PIN GPIO_NUM_19

void app_main(void)
{
    ESP_ERROR_CHECK(dht22_init(DHT_PIN));

    while (1) {
        dht22_reading_t r;
        esp_err_t err = dht22_read(&r);

        if (err == ESP_OK) {
            printf("Temp: %.1f°C  Humidity: %.1f%%\n", r.temperature, r.humidity);
        } else {
            printf("DHT22 read failed: %s\n", esp_err_to_name(err));
        }

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}