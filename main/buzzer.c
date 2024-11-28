#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "buzzer.h"

#define TAG "BUZZER"

static bool is_buzzer_playing = false;

void buzzer_init(void)
{
    ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = 2000, 
        .clk_cfg = LEDC_AUTO_CLK};
    ledc_timer_config(&ledc_timer);

    ledc_channel_config_t ledc_channel = {
        .gpio_num = BUZZER_PIN,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0};
    ledc_channel_config(&ledc_channel);

    ESP_LOGI(TAG, "Buzzer initialized and silent.");
}

void buzzer_play_tone(int frequency, int duration_ms)
{
    if (!is_buzzer_playing)
    {
        is_buzzer_playing = true;

        esp_err_t err = ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, frequency);
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "Failed to set frequency: %d", err);
            is_buzzer_playing = false;
            return;
        }

        int duty_cycle = (1 << LEDC_TIMER_10_BIT) / 2; 
        err = ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty_cycle);
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "Failed to set duty cycle: %d", err);
            is_buzzer_playing = false;
            return;
        }

        ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
        ESP_LOGI(TAG, "Playing tone: %d Hz for %d ms", frequency, duration_ms);

        vTaskDelay(pdMS_TO_TICKS(duration_ms));

        ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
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
        esp_err_t ret = ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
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
