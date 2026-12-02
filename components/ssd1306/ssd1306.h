#pragma once

#include <stdint.h>
#include "driver/i2c_master.h"

esp_err_t ssd1306_init(i2c_master_dev_handle_t dev);
void ssd1306_clear(void);
void ssd1306_text(uint8_t x, uint8_t y, const char *text);
void ssd1306_invert_text(uint8_t x, uint8_t y, uint8_t width,
                         const char *text);
void ssd1306_flush(i2c_master_dev_handle_t dev);
