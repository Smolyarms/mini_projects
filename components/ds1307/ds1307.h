#pragma once

#include <time.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

esp_err_t ds1307_init(i2c_master_bus_handle_t bus, i2c_master_dev_handle_t *dev);
esp_err_t ds1307_read(i2c_master_dev_handle_t dev, struct tm *tm);
esp_err_t ds1307_write(i2c_master_dev_handle_t dev, const struct tm *tm);
uint32_t ds1307_to_unix(const struct tm *tm);
void ds1307_from_unix(uint32_t unix_time, struct tm *tm);
