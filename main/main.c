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

#define BUTTON_GPIO GPIO_NUM_0
#define PIR_SENSOR_PIN GPIO_NUM_8

esp_err_t err;

static const char *TAG = "PIR_LightSleep";

#define WDT_TIMEOUT_SECONDS 5
char lcd_message[50] = "Start";
bool update_lcd_flag = false;

// Declare the task handle
TaskHandle_t ultrasonic_task_handle = NULL;
TaskHandle_t pir_task_handle = NULL;
TaskHandle_t buzzer_task_handle = NULL;
// TaskHandle_t lcd_task_handle = NULL;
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
            ESP_LOGI(TAG, "No motion detected. Entering light sleep...");
            vTaskDelay(pdMS_TO_TICKS(50));

            // esp_task_wdt_reset();
            //  esp_task_wdt_delete(ultrasonic_task_handle);
            // esp_task_wdt_delete(pir_task_handle);
            // esp_task_wdt_delete(buzzer_task_handle);
            esp_light_sleep_start();
        }
        else
        {
            ESP_LOGI(TAG, "Motion detected! Waking up...");
            xTaskNotifyGive(ultrasonic_task_handle);
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

// Callback to handle distance readings
void handle_distance(float distance)
{

    if (distance > 50)
    {

        snprintf(lcd_message, sizeof(lcd_message), " ");
    }
    else if (distance < 10)
    {
        snprintf(lcd_message, sizeof(lcd_message), "ALERT! %.2f cm", distance);
    }
    else if (distance < 30)
    {

        snprintf(lcd_message, sizeof(lcd_message), "Warning! %.2f cm", distance);
    }

    update_lcd_flag = true; // Set the flag to update LCD
}

void lcd_display_task(void *arg)
{
    // Add the task to the watchdog
    esp_err_t ret = esp_task_wdt_add(NULL);
    if (ret == ESP_OK)
    {
        printf("LCD Display Task successfully added to watchdog.\n");
    }
    else
    {
        printf("Failed to add LCD Display Task to watchdog. Error: %d\n", ret);
    }

    while (1)
    {
        if (update_lcd_flag)
        {
            // Update the LCD with the latest message
            lcd_remove_text();
            lcd_display_text(lcd_message); // Display the updated message
            update_lcd_flag = false;       // Reset the flag
        }
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void buzzer_task1(void *arg)
{
    // Add the task to the watchdog
    esp_err_t ret = esp_task_wdt_add(NULL);
    if (ret == ESP_OK)
    {
        printf("LCD Display Task successfully added to watchdog.\n");
    }
    else
    {
        printf("Failed to add LCD Display Task to watchdog. Error: %d\n", ret);
    }

    while (1)
    {
        if (update_lcd_flag)
        {
            buzzer_play_tone(2000, 500);
            esp_task_wdt_reset();
            // Play another tone (e.g., 1 kHz for 1 second)
            buzzer_play_tone(1000, 1000);
        }
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// Task for initializing the PIR sensor GPIO
void pir_sensor_task(void *pvParameter)
{
    // esp_task_wdt_add(pir_task_handle);
    // Configure PIR sensor GPIO
    gpio_set_direction(PIR_SENSOR_PIN, GPIO_MODE_INPUT);
    gpio_pullup_en(PIR_SENSOR_PIN); // Enable pull-up resistor if needed

    ESP_LOGI(TAG, "PIR sensor GPIO initialized.");

    // Task can either run indefinitely or terminate after initialization
    vTaskDelete(NULL); // Delete this task as it's no longer needed
}

void ultrasonic_task(void *arg)
{
    printf("Ultrasonic task active.\n");

    esp_err_t ret = esp_task_wdt_add(NULL);
    if (ret == ESP_OK)
    {
        printf("Task successfully added to TWDT.\n");
    }
    else
    {
        printf("Failed to add task to TWDT. Error: %d\n", ret);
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
    // Initialize the TRIG and ECHO pins
    gpio_set_direction(TRIG_PIN, GPIO_MODE_OUTPUT);
    gpio_set_direction(ECHO_PIN, GPIO_MODE_INPUT);

    // Define the task watchdog configuration
    xTaskCreate(initialize_watchdog, "WDT_Init_Task", 2048, NULL, 5, NULL);
    xTaskCreate(ultrasonic_task, "ultrasonic_task", 4096, NULL, 5, &ultrasonic_task_handle);
    xTaskCreate(pir_sensor_task, "PIR Task", 4096, NULL, 5, &pir_task_handle);

    ESP_ERROR_CHECK(lcd_init());
    buzzer_init();

    // Create the LCD display task
    xTaskCreate(lcd_display_task, "LCD_Display_Task", 2048, NULL, 5, NULL);

    xTaskCreate(buzzer_task1, "buzzer_task", 2048, NULL, 5, &buzzer_task_handle);

    xTaskCreate(light_sleep_task, "Light Sleep Task", 2048, NULL, 5, NULL);

    // xTaskCreate(lcd_task, "lcd_task", 2048, NULL, 5, &lcd_task_handle);
}

// // Button task (monitors button press)
// void button_task(void *arg)
// {
//     static bool last_button_state = 0;
//     bool current_button_state = 0;

//     while (1)
//     {
//         current_button_state = gpio_get_level(BUTTON_GPIO); // Read the button state

//         // If button is pressed (active-low button)
//         if (current_button_state == 0 && last_button_state == 1)
//         {
//             ESP_LOGI("BUTTON", "Button pressed");

//             // If PIR task is running, stop it
//             if (pir_task_handle != NULL)
//             {
//                 ESP_LOGI("BUTTON", "Stopping PIR task");
//                 vTaskDelete(pir_task_handle); // Stop PIR task
//                 pir_task_handle = NULL;
//             }
//             // If PIR task is not running, start it
//             else
//             {
//                 ESP_LOGI("BUTTON", "Starting PIR task");
//                 xTaskCreate(&pir_task, "pir_task", 2048, NULL, 5, &pir_task_handle);
//             }
//         }

//         last_button_state = current_button_state;
//         vTaskDelay(pdMS_TO_TICKS(50)); // Debounce delay
//         esp_task_wdt_reset();
//     }
// }

// void buzzer_task(void *pvParameter)
// {
//     // esp_task_wdt_add(buzzer_task_handle);
//     // Set the buzzer pin as output
//     gpio_set_direction(BUZZER_PIN, GPIO_MODE_OUTPUT);

//     while (1)
//     {
//         // Turn buzzer on
//         gpio_set_level(BUZZER_PIN, 1);
//         ESP_LOGI("BUZZER", "Buzzer ON");
//         vTaskDelay(10000 / portTICK_PERIOD_MS); // Wait for 1 second

//         // Turn buzzer off
//         gpio_set_level(BUZZER_PIN, 0);
//         ESP_LOGI("BUZZER", "Buzzer OFF");
//         vTaskDelay(10000 / portTICK_PERIOD_MS); // Wait for 1 second
//         esp_task_wdt_reset();
//     }
// }

// Function to read distance from the ultrasonic sensor
// void read_ultrasonic_distance(void *arg)
// {
//     printf("Ultrasonic task active.\n");
//       esp_err_t ret = esp_task_wdt_add(NULL);  // Add this task to the watchdog
//     if (ret == ESP_OK) {
//         printf("Task 1 successfully added to TWDT.\n");
//     } else {
//         printf("Task 1 failed to add to TWDT. Error: %d\n", ret);
//     }
//     uint32_t duration;
//     float distance;

//     while (1)
//     {
//         // Wait for notification from PIR task to start detection
//         ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

//         // Clear the TRIG pin by setting it LOW
//         gpio_set_level(TRIG_PIN, 0);
//         vTaskDelay(2 / portTICK_PERIOD_MS);

//         // Send a 10-microsecond pulse to the TRIG pin
//         gpio_set_level(TRIG_PIN, 1);
//         vTaskDelay(10 / portTICK_PERIOD_MS);
//         gpio_set_level(TRIG_PIN, 0);

//         // Measure the pulse duration from the ECHO pin
//         int64_t pulse_start = esp_timer_get_time();
//         while (gpio_get_level(ECHO_PIN) == 0)
//         {
//             pulse_start = esp_timer_get_time();
//         }

//         int64_t pulse_end = esp_timer_get_time();
//         while (gpio_get_level(ECHO_PIN) == 1)
//         {
//             pulse_end = esp_timer_get_time();
//         }

//         // Calculate pulse duration in microseconds
//         duration = pulse_end - pulse_start;

//         // Calculate the distance (in cm) using the speed of sound (343 m/s or 0.0344 cm/µs)
//         distance = (duration * 0.0344) / 2;

//         // Output the distance
//         printf("Distance: %.2f cm\n", distance);

//        esp_task_wdt_reset();

//         // Short delay before the next measurement
//         vTaskDelay(500 / portTICK_PERIOD_MS);
//     }
// }
