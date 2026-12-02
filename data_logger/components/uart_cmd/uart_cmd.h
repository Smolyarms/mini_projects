#pragma once

#include "esp_err.h"
#include "ds1307.h"
#include "history.h"

typedef struct {
    i2c_master_dev_handle_t rtc;
    bool sensor_ok;
    int16_t temp_x100;
    uint16_t hum_x100;
    uint16_t press_x10;
} uart_context_t;

esp_err_t uart_cmd_init(void);
void uart_cmd_poll(uart_context_t *context);
