#ifndef LCD_H
#define LCD_H

#include "esp_err.h"


esp_err_t lcd_init(void);
void lcd_display_text(const char *text);
void lcd_remove_text(void);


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

#endif // LCD_H