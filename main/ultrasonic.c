#include "ultrasonic.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


void ultrasonic_sensor_init() {
   
    gpio_config_t trig_config = {
        .pin_bit_mask = (1ULL << TRIG_PIN),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&trig_config);

   
    gpio_config_t echo_config = {
        .pin_bit_mask = (1ULL << ECHO_PIN),
        .mode = GPIO_MODE_INPUT,
    };
    gpio_config(&echo_config);
}

void ultrasonic_sensor_read(distance_callback_t callback) {
   
    gpio_set_level(TRIG_PIN, 0);
    vTaskDelay(2 / portTICK_PERIOD_MS);
    gpio_set_level(TRIG_PIN, 1);
    vTaskDelay(10 / portTICK_PERIOD_MS);
    gpio_set_level(TRIG_PIN, 0);

    int64_t pulse_start = esp_timer_get_time();
    while (gpio_get_level(ECHO_PIN) == 0) {
        pulse_start = esp_timer_get_time();
    }

    int64_t pulse_end = esp_timer_get_time();
    while (gpio_get_level(ECHO_PIN) == 1) {
        pulse_end = esp_timer_get_time();
    }

    uint32_t duration = pulse_end - pulse_start;

    float distance = (duration * 0.0344) / 2;

    if (callback) {
        callback(distance);
    }
}
