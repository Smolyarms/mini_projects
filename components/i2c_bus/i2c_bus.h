#pragma once

#include "driver/i2c_master.h"

esp_err_t i2c_bus_init(i2c_master_bus_handle_t *bus);
i2c_master_dev_handle_t i2c_bus_add_device(i2c_master_bus_handle_t bus,
                                           uint16_t address);
