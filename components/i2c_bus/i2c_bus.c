#include "i2c_bus.h"

#include "driver/gpio.h"
#include "esp_log.h"

#define I2C_PORT I2C_NUM_0
#define I2C_SDA  GPIO_NUM_8
#define I2C_SCL  GPIO_NUM_9
#define I2C_FREQ 400000

esp_err_t i2c_bus_init(i2c_master_bus_handle_t *bus)
{
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_PORT,
        .sda_io_num = I2C_SDA,
        .scl_io_num = I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&cfg, bus);
}

i2c_master_dev_handle_t i2c_bus_add_device(i2c_master_bus_handle_t bus,
                                           uint16_t address)
{
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = address,
        .scl_speed_hz = I2C_FREQ,
    };
    i2c_master_dev_handle_t dev = NULL;
    if (i2c_master_bus_add_device(bus, &cfg, &dev) != ESP_OK) {
        return NULL;
    }
    return dev;
}
