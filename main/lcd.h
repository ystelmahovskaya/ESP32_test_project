#ifndef LCD_H
#define LCD_H

#include "esp_err.h"
#include <stdbool.h>


esp_err_t lcd_init(void);
void lcd_display_text(const char *text);
void lcd_remove_text(void);
void lcd_backlight_control(bool turn_on);


#define I2C_NUM I2C_NUM_0
#define I2C_MASTER_SCL_IO GPIO_NUM_17 
#define I2C_MASTER_SDA_IO GPIO_NUM_16  
#define I2C_MASTER_NUM 0             
#define I2C_MASTER_FREQ_HZ 400000    
#define I2C_MASTER_TX_BUF_DISABLE 0   
#define I2C_MASTER_RX_BUF_DISABLE 0  
#define I2C_MASTER_TIMEOUT_MS 1000
#define SLAVE_ADDRESS_LCD 0x4E >> 1
#define LCD_QUEUE_SIZE 5
#define LCD_CMD_BACKLIGHT_ON  0x08  // Backlight ON bit
#define LCD_CMD_BACKLIGHT_OFF 0x00  // Backlight OFF bit

#endif // LCD_H