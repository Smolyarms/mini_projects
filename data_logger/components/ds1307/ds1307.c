#include "ds1307.h"

#include <string.h>

#define DS1307_ADDR 0x68

static uint8_t bcd2bin(uint8_t v) { return (uint8_t)(((v >> 4) * 10) + (v & 0x0F)); }
static uint8_t bin2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

esp_err_t ds1307_init(i2c_master_bus_handle_t bus, i2c_master_dev_handle_t *dev)
{
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = DS1307_ADDR,
        .scl_speed_hz = 400000,
    };
    return i2c_master_bus_add_device(bus, &cfg, dev);
}

esp_err_t ds1307_read(i2c_master_dev_handle_t dev, struct tm *tm)
{
    uint8_t reg = 0, data[7];
    esp_err_t err = i2c_master_transmit_receive(dev, &reg, 1, data, sizeof(data), 100);
    if (err != ESP_OK) return err;
    if (data[0] & 0x80) return ESP_ERR_INVALID_STATE;

    memset(tm, 0, sizeof(*tm));
    tm->tm_sec = bcd2bin(data[0] & 0x7F);
    tm->tm_min = bcd2bin(data[1] & 0x7F);
    tm->tm_hour = bcd2bin(data[2] & 0x3F);
    tm->tm_mday = bcd2bin(data[4] & 0x3F);
    tm->tm_mon = bcd2bin(data[5] & 0x1F) - 1;
    tm->tm_year = bcd2bin(data[6]) + 100;
    tm->tm_isdst = -1;
    mktime(tm);
    return ESP_OK;
}

esp_err_t ds1307_write(i2c_master_dev_handle_t dev, const struct tm *tm)
{
    uint8_t data[8] = {
        0,
        bin2bcd((uint8_t)tm->tm_sec),
        bin2bcd((uint8_t)tm->tm_min),
        bin2bcd((uint8_t)tm->tm_hour),
        bin2bcd((uint8_t)(tm->tm_wday + 1)),
        bin2bcd((uint8_t)tm->tm_mday),
        bin2bcd((uint8_t)(tm->tm_mon + 1)),
        bin2bcd((uint8_t)(tm->tm_year - 100)),
    };
    return i2c_master_transmit(dev, data, sizeof(data), 100);
}

uint32_t ds1307_to_unix(const struct tm *tm)
{
    struct tm copy = *tm;
    copy.tm_isdst = 0;
    time_t unix_time = mktime(&copy);
    return unix_time > 0 ? (uint32_t)unix_time : 0;
}

void ds1307_from_unix(uint32_t unix_time, struct tm *tm)
{
    time_t value = (time_t)unix_time;
    struct tm *converted = gmtime(&value);
    if (converted) *tm = *converted;
}
