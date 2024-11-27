#ifndef LCD_H
#define LCD_H

#include "esp_err.h"

// Function prototypes
esp_err_t lcd_init(void);
void lcd_clear(void);
void lcd_put_cur(int row, int col);
void lcd_display_text(const char *text);
void lcd_remove_text(void);
void lcd_turn_on(void);
void lcd_turn_off(void);

// Define lcd
#define I2C_NUM I2C_NUM_0
#define I2C_MASTER_SCL_IO GPIO_NUM_17 /*!< I2C master clock */
#define I2C_MASTER_SDA_IO GPIO_NUM_16  /*!< I2C master data  */
#define I2C_MASTER_NUM 0              /*!< I2C master i2c port number */
#define I2C_MASTER_FREQ_HZ 400000     /*!< I2C master clock frequency */
#define I2C_MASTER_TX_BUF_DISABLE 0   /*!< I2C master doesn't need buffer */
#define I2C_MASTER_RX_BUF_DISABLE 0   /*!< I2C master doesn't need buffer */
#define I2C_MASTER_TIMEOUT_MS 1000
#define SLAVE_ADDRESS_LCD 0x4E >> 1
#define LCD_QUEUE_SIZE 5

#endif // LCD_H