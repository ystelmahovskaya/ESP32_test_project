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

static const char *TAG = "PIR_LightSleep";

char lcd_message[50] = "Start";
bool update_lcd_flag = false;

// Declare the task handle
TaskHandle_t ultrasonic_task_handle = NULL;
TaskHandle_t pir_task_handle = NULL;
TaskHandle_t buzzer_task_handle = NULL;
TaskHandle_t lcd_task_handle = NULL;
// TaskHandle_t button_task_handle = NULL;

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
            // snprintf(lcd_message, sizeof(lcd_message), " ");
            ESP_LOGI(TAG, "No motion detected. Entering light sleep...");
            lcd_remove_text();
            vTaskDelay(pdMS_TO_TICKS(50));

            esp_task_wdt_reset();
            esp_light_sleep_start();
        }
        else
        {
            ESP_LOGI(TAG, "Motion detected! Waking up...");
            xTaskNotifyGive(ultrasonic_task_handle);
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void lcd_display_task(void *arg)
{

    esp_err_t ret = esp_task_wdt_add(NULL);
    if (ret == ESP_OK)
    {
        printf("Task lcd_display_task successfully added to watchdog.\n");
    }
    else
    {
        printf("Failed to add LCD Display Task to watchdog. Error: %d\n", ret);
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

static bool buzzer_enabled = true; // Flag to control whether the buzzer should play

void buzzer_task(void *arg)
{
    esp_err_t ret = esp_task_wdt_add(NULL);
    if (ret == ESP_OK)
    {
        printf("Task buzzer_task successfully added to watchdog.\n");
    }
    else
    {
        printf("Failed to add buzzer_task to watchdog. Error: %d\n", ret);
    }

    buzzer_init();

    while (1)
    {
        // Wait for a notification with a timeout to reset the watchdog
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2000)) == pdTRUE)
        {
            // Notification received, check if buzzer is enabled
            if (buzzer_enabled)
            {
                // Play tones if enabled
                buzzer_play_tone(1000, 1000);
                esp_task_wdt_reset();

                buzzer_play_tone(2000, 1000);
                esp_task_wdt_reset();
                //  vTaskDelay(pdMS_TO_TICKS(6000)); test watchdog
            }
            else
            {
                printf("Buzzer is disabled. Task is idle.\n");
                stop_buzzer(); // Ensure the buzzer is off
            }
        }
        else
        {
            // Timeout occurred, reset the watchdog to keep it alive
            printf("No notification received. Resetting watchdog.\n");
        }

        esp_task_wdt_reset(); // Ensure the watchdog is reset regularly
    }
}

// Function to enable the buzzer
void enable_buzzer(void)
{
    buzzer_enabled = true;
    printf("Buzzer enabled.\n");
}

// Function to disable the buzzer
void disable_buzzer(void)
{
    buzzer_enabled = false;
    printf("Buzzer disabled.\n");
}

// Callback to handle distance readings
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
    printf("Ultrasonic task active.\n");

    esp_err_t ret = esp_task_wdt_add(NULL);
    if (ret == ESP_OK)
    {
        printf("Task ultrasonic_task successfully added to TWDT.\n");
    }
    else
    {
        printf("Failed to add ultrasonic_task to TWDT. Error: %d\n", ret);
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
    gpio_config_t button_stop_config = {
        .pin_bit_mask = (1ULL << BUTTON_STOP), // Replace BUTTON_START with your GPIO pin number
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,      // Enable pull-up resistor
        .pull_down_en = GPIO_PULLDOWN_DISABLE, // Disable pull-down resistor
        .intr_type = GPIO_INTR_DISABLE         // No interrupts
    };
    gpio_config(&button_stop_config);
    static bool last_stable_state = 0; // The last stable button state
    static bool inactive_state = 0;    // Dynamically set inactive state
    bool current_button_state = 0;
    uint32_t last_change_time = 0;        // Timestamp of the last state change
    const uint32_t debounce_time_ms = 50; // Debounce time in milliseconds

    // Determine the button's inactive state
    inactive_state = gpio_get_level(BUTTON_STOP);
    ESP_LOGI("DEBUG", "Inactive state: %d", inactive_state);

    while (1)
    {

        // Read the current button state
        current_button_state = gpio_get_level(BUTTON_STOP);
        // ESP_LOGI("DEBUG", "Current button state: %d", current_button_state);

        // Check if the button state has changed
        if (current_button_state != last_stable_state)
        {
            // Get the current time
            uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;

            // If the state is stable for debounce_time_ms
            if (now - last_change_time > debounce_time_ms)
            {
                last_change_time = now;                   // Update last change time
                last_stable_state = current_button_state; // Update stable state

                // Detect a press event (from inactive to active)
                if (current_button_state != inactive_state)
                {
                    ESP_LOGI("BUTTON BUTTON_STOP", "Button pressed");

                    if (pir_task_handle != NULL)
                    {
                        vTaskDelete(pir_task_handle);
                        pir_task_handle = NULL;
                    }

                    if (ultrasonic_task_handle != NULL)
                    {
                        esp_task_wdt_delete(ultrasonic_task_handle); // Deregister from WDT
                        vTaskDelete(ultrasonic_task_handle);         // Delete the task
                        ultrasonic_task_handle = NULL;               // Nullify the handle
                    }

                    if (buzzer_task_handle != NULL)
                    {
                        esp_task_wdt_delete(buzzer_task_handle);
                        vTaskDelete(buzzer_task_handle);
                        buzzer_task_handle = NULL;
                    }
                    lcd_remove_text();
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10)); // Small delay for polling
    }
}

void button_start_task(void *arg)
{

    gpio_config_t button_start_config = {
        .pin_bit_mask = (1ULL << BUTTON_START), // Replace BUTTON_START with your GPIO pin number
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,      // Enable pull-up resistor
        .pull_down_en = GPIO_PULLDOWN_DISABLE, // Disable pull-down resistor
        .intr_type = GPIO_INTR_DISABLE         // No interrupts
    };
    gpio_config(&button_start_config);
    static bool last_stable_state = 0; // The last stable button state
    static bool inactive_state = 0;    // Dynamically set inactive state
    bool current_button_state = 0;
    uint32_t last_change_time = 0;        // Timestamp of the last state change
    const uint32_t debounce_time_ms = 50; // Debounce time in milliseconds

    // Determine the button's inactive state
    inactive_state = gpio_get_level(BUTTON_START);
    ESP_LOGI("DEBUG", "Inactive state: %d", inactive_state);

    while (1)
    {
        // Read the current button state
        current_button_state = gpio_get_level(BUTTON_START);
        // ESP_LOGI("DEBUG", "Current button state: %d", current_button_state);

        // Check if the button state has changed
        if (current_button_state != last_stable_state)
        {
            // Get the current time
            uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;

            // If the state is stable for debounce_time_ms
            if (now - last_change_time > debounce_time_ms)
            {
                last_change_time = now;                   // Update last change time
                last_stable_state = current_button_state; // Update stable state

                // Detect a press event (from inactive to active)
                if (current_button_state != inactive_state)
                {

                    char *data = read_string_from_nvs("storage", "dis");
                    if (data != NULL)
                    {
                        // Use the data

                        snprintf(lcd_message, sizeof(lcd_message), "Last value:");
                        update_lcd_flag = true;
                        vTaskDelay(pdMS_TO_TICKS(1000));

                        printf("Read data: %s\n", data);
                        snprintf(lcd_message, sizeof(lcd_message), data);
                        free(data); // Don't forget to free the memory when you're done
                        update_lcd_flag = true;
                    }

                    vTaskDelay(pdMS_TO_TICKS(3000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 5");
                    update_lcd_flag = true;
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 4");
                    update_lcd_flag = true;
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 3");
                    update_lcd_flag = true;
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 2");
                    update_lcd_flag = true;
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    snprintf(lcd_message, sizeof(lcd_message), "Starting in 1");
                    update_lcd_flag = true;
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

        vTaskDelay(pdMS_TO_TICKS(10)); // Small delay for polling
    }
}

// Task for initializing the PIR sensor GPIO
void init_task(void *pvParameter)
{
    // Configure PIR sensor GPIO
    gpio_set_direction(PIR_SENSOR_PIN, GPIO_MODE_INPUT);
    gpio_pullup_en(PIR_SENSOR_PIN);

    ESP_LOGI(TAG, "PIR sensor GPIO initialized.");

    // Initialize the TRIG and ECHO pins
    gpio_set_direction(TRIG_PIN, GPIO_MODE_OUTPUT);
    gpio_set_direction(ECHO_PIN, GPIO_MODE_INPUT);

    ESP_ERROR_CHECK(lcd_init());

    // Task can either run indefinitely or terminate after initialization
    vTaskDelete(NULL); // Delete this task as it's no longer needed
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
        printf("Task Watchdog initialized successfully.\n");
    }
    else if (ret == ESP_ERR_INVALID_STATE)
    {
        printf("TWDT already initialized or scheduler not running. Error: %d\n", ret);
    }
    else
    {
        printf("Failed to initialize TWDT. Error: %d\n", ret);
    }

    // Delete the initialization task
    vTaskDelete(NULL);
}

void app_main(void)
{

    // Define the task watchdog configuration
    xTaskCreate(initialize_watchdog, "initialize_watchdog", 2048, NULL, 5, NULL);
    xTaskCreate(init_task, "init_task", 4096, NULL, 5, NULL);
    xTaskCreate(lcd_display_task, "lcd_display_task", 2048, NULL, 5, &lcd_task_handle);
    xTaskCreate(button_stop_task, "button_stop_task", 4096, NULL, 5, NULL);
    xTaskCreate(button_start_task, "button_start_task", 4096, NULL, 5, NULL);
}
