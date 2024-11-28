#include "lcd.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include "unistd.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "LCD";

static void lcd_send_cmd(char cmd)
{
    char data_u = (cmd & 0xF0);
    char data_l = ((cmd << 4) & 0xF0);
    uint8_t data_t[4] = {
        data_u | 0x0C,
        data_u | 0x08,
        data_l | 0x0C,
        data_l | 0x08};

    esp_err_t err = i2c_master_write_to_device(I2C_NUM, SLAVE_ADDRESS_LCD, data_t, 4, I2C_MASTER_TIMEOUT_MS);
    if (err != ESP_OK)
        ESP_LOGE(TAG, "Error in sending command: %s", esp_err_to_name(err));
}

static void lcd_send_data(char data)
{
    char data_u = (data & 0xF0);
    char data_l = ((data << 4) & 0xF0);
    uint8_t data_t[4] = {
        data_u | 0x0D,
        data_u | 0x09,
        data_l | 0x0D,
        data_l | 0x09};

    esp_err_t err = i2c_master_write_to_device(I2C_NUM, SLAVE_ADDRESS_LCD, data_t, 4, I2C_MASTER_TIMEOUT_MS);
    if (err != ESP_OK)
        ESP_LOGE(TAG, "Error in sending data: %s", esp_err_to_name(err));
}

void lcd_clear(void)
{
    lcd_send_cmd(0x01);
    usleep(5000);
}

void lcd_put_cur(int row, int col)
{
    if (row == 0)
        col |= 0x80;
    else if (row == 1)
        col |= 0xC0;

    lcd_send_cmd(col);
}

esp_err_t lcd_init(void)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ,
    };

    ESP_ERROR_CHECK(i2c_param_config(I2C_MASTER_NUM, &conf));
    ESP_ERROR_CHECK(i2c_driver_install(I2C_MASTER_NUM, conf.mode, I2C_MASTER_RX_BUF_DISABLE, I2C_MASTER_TX_BUF_DISABLE, 0));

    usleep(50000);
    lcd_send_cmd(0x30);
    usleep(5000);
    lcd_send_cmd(0x30);
    usleep(200);
    lcd_send_cmd(0x30);
    usleep(10000);
    lcd_send_cmd(0x20);
    usleep(10000);

    lcd_send_cmd(0x28);
    usleep(1000);
    lcd_send_cmd(0x08);
    usleep(1000);
    lcd_clear();
    lcd_send_cmd(0x06);
    usleep(1000);
    lcd_send_cmd(0x0C);
    usleep(1000);

    ESP_LOGI(TAG, "LCD initialized successfully");
    return ESP_OK;
}

void lcd_display_text(const char *text)
{
    lcd_clear();
    lcd_put_cur(0, 0);

    while (*text)
    {
        lcd_send_data(*text++);
    }
}

void lcd_remove_text(void)
{
    lcd_clear();
}

void lcd_backlight_control(bool turn_on)
{
    uint8_t backlight_cmd = turn_on ? LCD_CMD_BACKLIGHT_ON : LCD_CMD_BACKLIGHT_OFF;
      i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (SLAVE_ADDRESS_LCD << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, backlight_cmd, true);
    i2c_master_stop(cmd);
    i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
}
