#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "buzzer.h"

#define TAG "BUZZER"

static bool is_buzzer_playing = false; // Flag to track buzzer state

void buzzer_init(void)
{
    // Configure the LEDC timer
    ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = 2000, // Default frequency
        .clk_cfg = LEDC_AUTO_CLK};
    ledc_timer_config(&ledc_timer);

    // Configure the LEDC channel but start with a duty cycle of 0 (silent)
    ledc_channel_config_t ledc_channel = {
        .gpio_num = BUZZER_PIN,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0, // Silent
        .hpoint = 0};
    ledc_channel_config(&ledc_channel);

    ESP_LOGI(TAG, "Buzzer initialized and silent.");
}

void buzzer_play_tone(int frequency, int duration_ms)
{
    if (!is_buzzer_playing)
    {
        is_buzzer_playing = true;

        // Set the frequency for the buzzer
        esp_err_t err = ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, frequency);
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "Failed to set frequency: %d", err);
            is_buzzer_playing = false;
            return;
        }

        // Set the duty cycle to a value that produces sound
        int duty_cycle = (1 << LEDC_TIMER_10_BIT) / 2; // 50% duty cycle for a square wave
        err = ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty_cycle);
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "Failed to set duty cycle: %d", err);
            is_buzzer_playing = false;
            return;
        }

        // Apply the duty cycle
        ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
        ESP_LOGI(TAG, "Playing tone: %d Hz for %d ms", frequency, duration_ms);

        // Keep the tone active for the specified duration
        vTaskDelay(pdMS_TO_TICKS(duration_ms));

        // Stop the buzzer after the duration
        ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0); // Set pin to LOW
        ESP_LOGI(TAG, "Tone stopped.");
        is_buzzer_playing = false;
    }
    else
    {
        ESP_LOGW(TAG, "Buzzer is already playing a tone!");
    }
}

void stop_buzzer()
{
    if (is_buzzer_playing)
    {
        // Stop the PWM signal to ensure the buzzer is silent
        esp_err_t ret = ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0); // Set pin to LOW
        if (ret == ESP_OK)
        {
            ESP_LOGI(TAG, "Buzzer stopped successfully.");
        }
        else
        {
            ESP_LOGE(TAG, "Failed to stop buzzer. Error: %d", ret);
        }

        is_buzzer_playing = false;
    }
    else
    {
        ESP_LOGW(TAG, "Buzzer is not currently playing.");
    }
}
