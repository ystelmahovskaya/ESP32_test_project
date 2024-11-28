#include <stdio.h>
#include "driver/gpio.h"
#include "esp_system.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include "esp_task_wdt.h"
#include "esp_mac.h"
#include "esp_sleep.h"
#include "lcd.h"
#include "ultrasonic.h"
#include "buzzer.h"
#include "flash.h"
#include <time.h>

#define BUTTON_STOP GPIO_NUM_9
#define BUTTON_START GPIO_NUM_46

#define PIR_SENSOR_PIN GPIO_NUM_8
#define DISTANCE_ALERT_THRESHOLD 10.0f
#define DISTANCE_WARNING_THRESHOLD 30.0f
#define WDT_TIMEOUT_SECONDS 5

esp_err_t err;

static const char *TAG = "ITHS_PROJ";

char lcd_message[50] = "Start";
bool update_lcd_flag = false;

TaskHandle_t ultrasonic_task_handle = NULL;
TaskHandle_t pir_task_handle = NULL;
TaskHandle_t buzzer_task_handle = NULL;
TaskHandle_t lcd_task_handle = NULL;
TaskHandle_t button_start_task_handle = NULL;
TaskHandle_t button_stop_task_handle = NULL;

void light_sleep_task(void *pvParameter)
{
    ESP_LOGI(TAG, "Configuring GPIO wakeup on PIR sensor...");
    esp_sleep_enable_gpio_wakeup();
    esp_sleep_enable_ext1_wakeup(1ULL << PIR_SENSOR_PIN, ESP_EXT1_WAKEUP_ANY_HIGH);

    while (1)
    {
        int pir_state = gpio_get_level(PIR_SENSOR_PIN);

        if (pir_state == 0)
        {
            ESP_LOGI(TAG, "No motion detected. Entering light sleep...");
            lcd_remove_text();
            lcd_backlight_control(false);
            vTaskDelay(pdMS_TO_TICKS(50));

            esp_task_wdt_reset();
            esp_light_sleep_start();
        }
        else
        {
            ESP_LOGI(TAG, "Motion mode");
            lcd_backlight_control(true);
            xTaskNotifyGive(ultrasonic_task_handle);
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void lcd_display_task(void *arg)
{

    esp_err_t ret = esp_task_wdt_add(lcd_task_handle);
    if (ret == ESP_OK)
    {
        ESP_LOGI(TAG, "Task lcd_display_task successfully added to watchdog.");
    }
    else
    {
        ESP_LOGE(TAG, "Failed to add LCD Display Task to watchdog. Error: %d", ret);
    }

    while (1)
    {
        if (update_lcd_flag)
        {
            lcd_remove_text();
            lcd_display_text(lcd_message);
            update_lcd_flag = false;
        }
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

static bool buzzer_enabled = true;

void buzzer_task(void *arg)
{
    esp_err_t ret = esp_task_wdt_add(buzzer_task_handle);
    if (ret == ESP_OK)
    {
        ESP_LOGI(TAG, "Task buzzer_task successfully added to watchdog.");
    }
    else
    {
        ESP_LOGE(TAG, "Failed to add buzzer_task to watchdog. Error: %d", ret);
    }

    buzzer_init();

    while (1)
    {
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2000)) == pdTRUE)
        {

            if (buzzer_enabled)
            {
                buzzer_play_tone(1000, 1000);
                esp_task_wdt_reset();

                buzzer_play_tone(2000, 1000);
                esp_task_wdt_reset();
            }
            else
            {
                ESP_LOGW(TAG, "Buzzer is disabled. Task is idle.");
                stop_buzzer();
            }
        }
        else
        {
            ESP_LOGW(TAG, "No notification received. Resetting watchdog.");
        }

        esp_task_wdt_reset();
    }
}

void enable_buzzer(void)
{
    buzzer_enabled = true;
    ESP_LOGI(TAG, "Buzzer enabled.");
}

void disable_buzzer(void)
{
    buzzer_enabled = false;
    ESP_LOGI(TAG, "Buzzer disabled.");
}

void handle_distance(float distance)
{

    if (distance > DISTANCE_WARNING_THRESHOLD)
    {
        disable_buzzer();
        snprintf(lcd_message, sizeof(lcd_message), "Safe: %.2f cm", distance);
    }
    else if (distance <= DISTANCE_ALERT_THRESHOLD)
    {
        xTaskNotifyGive(buzzer_task_handle);
        enable_buzzer();
        snprintf(lcd_message, sizeof(lcd_message), "ALERT! %.2f cm", distance);
    }
    else
    {
        disable_buzzer();
        snprintf(lcd_message, sizeof(lcd_message), "Warning! %.2f cm", distance);
    }
    write_string_to_nvs("storage", "dis", lcd_message);
    update_lcd_flag = true;
}

void ultrasonic_task(void *arg)
{
    ESP_LOGI(TAG, "Ultrasonic task active.");

    esp_err_t ret = esp_task_wdt_add(NULL);
    if (ret == ESP_OK)
    {
        ESP_LOGI(TAG, "Task ultrasonic_task successfully added to TWDT.");
    }
    else
    {
        ESP_LOGE(TAG, "Failed to add ultrasonic_task to TWDT. Error: %d", ret);
    }

    ultrasonic_sensor_init();

    while (1)
    {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        ultrasonic_sensor_read(handle_distance);
        esp_task_wdt_reset();
        vTaskDelay(500 / portTICK_PERIOD_MS);
    }
}

void button_stop_task(void *arg)
{
    esp_err_t ret = esp_task_wdt_add(button_stop_task_handle);
    if (ret == ESP_OK)
    {
        ESP_LOGI(TAG, "Task button_stop_task successfully added to watchdog.");
    }
    else
    {
        ESP_LOGE(TAG, "Failed to add button_stop_task to watchdog. Error: %d", ret);
    }

    gpio_config_t button_stop_config = {
        .pin_bit_mask = (1ULL << BUTTON_STOP),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&button_stop_config);
    static bool last_stable_state = 0;
    static bool inactive_state = 0;
    bool current_button_state = 0;
    uint32_t last_change_time = 0;
    const uint32_t debounce_time_ms = 50;

    inactive_state = gpio_get_level(BUTTON_STOP);
    ESP_LOGI("DEBUG", "Inactive state: %d", inactive_state);

    gpio_wakeup_enable(BUTTON_STOP, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();

    while (1)
    {

        current_button_state = gpio_get_level(BUTTON_STOP);

        if (current_button_state != last_stable_state)
        {

            uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;

            if (now - last_change_time > debounce_time_ms)
            {
                last_change_time = now;
                last_stable_state = current_button_state;

                if (current_button_state != inactive_state)
                {
                    ESP_LOGI("BUTTON_STOP", "Button pressed");

                    if (pir_task_handle != NULL)
                    {
                        vTaskDelete(pir_task_handle);
                        pir_task_handle = NULL;
                    }

                    if (ultrasonic_task_handle != NULL)
                    {
                        esp_task_wdt_delete(ultrasonic_task_handle);
                        vTaskDelete(ultrasonic_task_handle);
                        ultrasonic_task_handle = NULL;
                    }

                    if (buzzer_task_handle != NULL)
                    {
                        esp_task_wdt_delete(buzzer_task_handle);
                        vTaskDelete(buzzer_task_handle);
                        buzzer_task_handle = NULL;
                    }
                    lcd_remove_text();
                    lcd_backlight_control(false);
                }
            }
        }
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void button_start_task(void *arg)
{

    esp_err_t ret = esp_task_wdt_add(button_start_task_handle);
    if (ret == ESP_OK)
    {
        ESP_LOGI(TAG, "Task button_start_task successfully added to watchdog.");
    }
    else
    {
        ESP_LOGE(TAG, "Failed to add button_start_task to watchdog. Error: %d", ret);
    }

    gpio_config_t button_start_config = {
        .pin_bit_mask = (1ULL << BUTTON_START),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&button_start_config);
    static bool last_stable_state = 0;
    static bool inactive_state = 0;
    bool current_button_state = 0;
    uint32_t last_change_time = 0;
    const uint32_t debounce_time_ms = 50;

    inactive_state = gpio_get_level(BUTTON_START);
    ESP_LOGI("DEBUG", "Inactive state: %d", inactive_state);

    while (1)
    {

        current_button_state = gpio_get_level(BUTTON_START);

        if (current_button_state != last_stable_state)
        {

            uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;

            if (now - last_change_time > debounce_time_ms)
            {
                last_change_time = now;
                last_stable_state = current_button_state;

                if (current_button_state != inactive_state)
                {

                    char *data = read_string_from_nvs("storage", "dis");
                    if (data != NULL)
                    {

                        snprintf(lcd_message, sizeof(lcd_message), "Last value:");
                        update_lcd_flag = true;
                        vTaskDelay(pdMS_TO_TICKS(1000));
                        esp_task_wdt_reset();

                        ESP_LOGI("NVS_READ", "Read data: %s", data);
                        snprintf(lcd_message, sizeof(lcd_message), data);
                        free(data);
                        update_lcd_flag = true;
                    }
                    esp_task_wdt_reset();
                    vTaskDelay(pdMS_TO_TICKS(3000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 5");
                    update_lcd_flag = true;
                    esp_task_wdt_reset();
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 4");
                    update_lcd_flag = true;
                    esp_task_wdt_reset();
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 3");
                    update_lcd_flag = true;
                    esp_task_wdt_reset();
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 2");
                    update_lcd_flag = true;
                    esp_task_wdt_reset();
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 1");
                    update_lcd_flag = true;
                    esp_task_wdt_reset();
                    vTaskDelay(pdMS_TO_TICKS(1000));

                    if (buzzer_task_handle == NULL)
                    {
                        xTaskCreate(ultrasonic_task, "ultrasonic_task", 4096, NULL, 5, &ultrasonic_task_handle);
                        xTaskCreate(buzzer_task, "buzzer_task", 4096, NULL, 5, &buzzer_task_handle);
                        xTaskCreate(light_sleep_task, "light_sleep_task", 2048, NULL, 5, &pir_task_handle);
                    }
                }
            }
        }
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void init_task(void *pvParameter)
{

    gpio_set_direction(PIR_SENSOR_PIN, GPIO_MODE_INPUT);
    gpio_pullup_en(PIR_SENSOR_PIN);

    ESP_LOGI(TAG, "PIR sensor GPIO initialized.");

    gpio_set_direction(TRIG_PIN, GPIO_MODE_OUTPUT);
    gpio_set_direction(ECHO_PIN, GPIO_MODE_INPUT);

    ESP_ERROR_CHECK(lcd_init());
    lcd_backlight_control(false);

    vTaskDelete(NULL);
}

void initialize_watchdog(void *param)
{
    esp_task_wdt_deinit();

    esp_task_wdt_config_t config = {
        .timeout_ms = 5000,
        .trigger_panic = true,
        .idle_core_mask = (1 << 0) | (1 << 1)};

    esp_err_t ret = esp_task_wdt_init(&config);

    if (ret == ESP_OK)
    {
        ESP_LOGI(TAG, "Task Watchdog initialized successfully.");
    }
    else if (ret == ESP_ERR_INVALID_STATE)
    {
        ESP_LOGE(TAG, "TWDT already initialized or scheduler not running. Error: %d", ret);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to initialize TWDT. Error: %d", ret);
    }

    vTaskDelete(NULL);
}

void app_main(void)
{

    xTaskCreate(initialize_watchdog, "initialize_watchdog", 2048, NULL, 5, NULL);
    xTaskCreate(init_task, "init_task", 4096, NULL, 5, NULL);
    xTaskCreate(lcd_display_task, "lcd_display_task", 2048, NULL, 5, &lcd_task_handle);
    xTaskCreate(button_stop_task, "button_stop_task", 4096, NULL, 5, &button_stop_task_handle);
    xTaskCreate(button_start_task, "button_start_task", 4096, NULL, 5, &button_start_task_handle);
}
