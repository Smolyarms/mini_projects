#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"

#include "i2c_bus.h"
#include "ssd1306.h"
#include "ds1307.h"
#include "bme280.h"
#include "encoder.h"
#include "history.h"
#include "uart_cmd.h"

#define OLED_ADDR 0x3C
#define BME_ADDR 0x76
#define I2C_TIMEOUT_MS 100
#define HISTORY_CAPACITY 1000
#define UI_TIMEOUT_US (30LL * 1000000LL)

_Static_assert(sizeof(record_t) == 10, "record_t must be 10 bytes");

static const char *TAG = "MINI_LOGGER";

typedef enum {
    UI_BROWSE, UI_HIST, UI_INTERVAL, UI_TIME, UI_CLEAR
} ui_mode_t;

static i2c_master_bus_handle_t i2c_bus;
static i2c_master_dev_handle_t oled_dev;
static i2c_master_dev_handle_t rtc_dev;
static i2c_master_dev_handle_t bme_dev;
static struct bme280_dev bme;
static bool bme_ok;

static int16_t current_temp;
static uint16_t current_hum;
static uint16_t current_press;
static struct tm current_tm;
static bool rtc_ok;
static bool rtc_stopped;

static ui_mode_t ui_mode = UI_BROWSE;
static int menu_index;
static int history_index;
static int interval_index = 3;
static int time_field;
static struct tm edit_tm;
static bool clear_yes;
static int64_t last_activity_us;
static uint32_t log_interval_s = 30;
static int64_t last_log_us;

static const char *menu_names[] = {"MAIN", "HISTORY", "INTERVAL", "SET TIME", "CLEAR LOG"};
#define MENU_COUNT 5
static const uint32_t interval_values[] = {1, 5, 10, 30, 60, 300, 900, 3600};
#define INTERVAL_COUNT 8

static BME280_INTF_RET_TYPE bme_read(uint8_t reg, uint8_t *data,
                                     uint32_t len, void *intf)
{
    i2c_master_dev_handle_t dev = (i2c_master_dev_handle_t)intf;
    esp_err_t err = i2c_master_transmit_receive(dev, &reg, 1, data, len,
                                                I2C_TIMEOUT_MS);
    return err == ESP_OK ? BME280_INTF_RET_SUCCESS : -1;
}

static BME280_INTF_RET_TYPE bme_write(uint8_t reg, const uint8_t *data,
                                      uint32_t len, void *intf)
{
    i2c_master_dev_handle_t dev = (i2c_master_dev_handle_t)intf;
    uint8_t buf[32];
    if (len > sizeof(buf) - 1) return -1;
    buf[0] = reg;
    memcpy(&buf[1], data, len);
    esp_err_t err = i2c_master_transmit(dev, buf, len + 1, I2C_TIMEOUT_MS);
    return err == ESP_OK ? BME280_INTF_RET_SUCCESS : -1;
}

static void bme_delay(uint32_t us, void *intf)
{
    (void)intf;
    esp_rom_delay_us(us);
}

static esp_err_t init_bme(void)
{
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BME_ADDR,
        .scl_speed_hz = 400000,
    };
    esp_err_t err = i2c_master_bus_add_device(i2c_bus, &cfg, &bme_dev);
    if (err != ESP_OK) return err;

    bme.intf = BME280_I2C_INTF;
    bme.read = bme_read;
    bme.write = bme_write;
    bme.delay_us = bme_delay;
    bme.intf_ptr = bme_dev;

    err = bme280_init(&bme) == BME280_OK ? ESP_OK : ESP_FAIL;
    if (err != ESP_OK) return err;

    struct bme280_settings settings;
    memset(&settings, 0, sizeof(settings));
    bme280_get_sensor_settings(&settings, &bme);
    settings.osr_h = BME280_OVERSAMPLING_1X;
    settings.osr_p = BME280_OVERSAMPLING_1X;
    settings.osr_t = BME280_OVERSAMPLING_1X;
    settings.filter = BME280_FILTER_COEFF_OFF;
    settings.standby_time = BME280_STANDBY_TIME_0_5_MS;

    if (bme280_set_sensor_settings(BME280_SEL_ALL_SETTINGS, &settings, &bme) != BME280_OK ||
        bme280_set_sensor_mode(BME280_POWERMODE_NORMAL, &bme) != BME280_OK) {
        return ESP_FAIL;
    }
    return ESP_OK;
}

static void read_sensors(void)
{
    esp_err_t rtc_result = ds1307_read(rtc_dev, &current_tm);
    rtc_ok = rtc_result == ESP_OK;
    rtc_stopped = rtc_result == ESP_ERR_INVALID_STATE;

#if defined(BME280_DOUBLE_ENABLE)
    struct bme280_data data;
    if (bme_ok && bme280_get_sensor_data(BME280_ALL, &data, &bme) == BME280_OK) {
        double tv = data.temperature;
        current_temp = (int16_t)(tv >= 0 ? tv * 100.0 + 0.5 : tv * 100.0 - 0.5);
        current_hum = (uint16_t)(data.humidity * 100.0 + 0.5);
        current_press = (uint16_t)(data.pressure / 10.0 + 0.5);
    } else {
        bme_ok = false;
#else
    struct bme280_data data;
    if (bme_ok && bme280_get_sensor_data(BME280_ALL, &data, &bme) == BME280_OK) {
        current_temp = (int16_t)data.temperature;
        current_hum = (uint16_t)((data.humidity * 100U + 512U) / 1024U);
#ifdef BME280_32BIT_ENABLE
        current_press = (uint16_t)((data.pressure + 5U) / 10U);
#else
        current_press = (uint16_t)((data.pressure + 500U) / 1000U);
#endif
    } else {
        bme_ok = false;
#endif
    }
}

static void add_log(void)
{
    if (!bme_ok) return;
    record_t record = {
        .timestamp = rtc_ok ? ds1307_to_unix(&current_tm) : 0,
        .temp_x100 = current_temp,
        .hum_x100 = current_hum,
        .press_x10 = current_press,
    };
    if (history_add(&record)) {
        ESP_LOGI(TAG, "LOG timestamp=%u temp=%d hum=%u press=%u",
                 (unsigned)record.timestamp, record.temp_x100,
                 record.hum_x100, record.press_x10);
    }
}

static void format_temp(char *out, size_t size)
{
    uint32_t whole = (uint32_t)abs(current_temp) / 100U;
    uint32_t hundredth = (uint32_t)abs(current_temp) % 100U;
    snprintf(out, size, "T %s%u.%02u^",
             current_temp < 0 ? "-" : "", (unsigned)whole, (unsigned)hundredth);
}

static void format_humidity(char *out, size_t size, uint16_t hum_x100)
{
    snprintf(out, size, "H %u.%02u%%",
             hum_x100 / 100U, hum_x100 % 100U);
}

static void format_interval(char *out, size_t size)
{
    uint32_t v = interval_values[interval_index];
    if (v >= 3600) snprintf(out, size, "1 H");
    else if (v >= 60) snprintf(out, size, "%u MIN", (unsigned)(v / 60));
    else snprintf(out, size, "%u SEC", (unsigned)v);
}

static void display_main(void)
{
    char line[32];
    ssd1306_clear();
    if (rtc_stopped) ssd1306_text(0, 0, "RTC STOPPED");
    else if (!rtc_ok) ssd1306_text(0, 0, "RTC ERROR");
    else {
        strftime(line, sizeof(line), "%Y-%m-%d %H:%M:%S", &current_tm);
        ssd1306_text(0, 0, line);
    }

    if (!bme_ok) ssd1306_text(0, 16, "SENSOR ERROR");
    else {
        format_temp(line, sizeof(line));
        ssd1306_text(0, 16, line);
        format_humidity(line, sizeof(line), current_hum);
        ssd1306_text(0, 27, line);
        snprintf(line, sizeof(line), "P %u.%u hPa", current_press / 10,
                 (unsigned)(current_press % 10));
        ssd1306_text(0, 38, line);
    }
}

static void display_history(void)
{
    char line[32];
    ssd1306_clear();
    ssd1306_text(0, 0, "HISTORY");
    record_t r;
    if (!history_get(history_index, &r)) ssd1306_text(0, 16, "NO RECORDS");
    else {
        char date[20] = "TIME UNKNOWN";
        if (r.timestamp) {
            time_t v = r.timestamp;
            struct tm *tm = gmtime(&v);
            if (tm) strftime(date, sizeof(date), "%m-%d %H:%M:%S", tm);
        }
        ssd1306_text(0, 10, date);
        uint32_t temp_abs = (uint32_t)abs(r.temp_x100);
        snprintf(line, sizeof(line), "T %s%u.%02u^",
                 r.temp_x100 < 0 ? "-" : "",
                 (unsigned)(temp_abs / 100U),
                 (unsigned)(temp_abs % 100U));
        ssd1306_text(0, 22, line);
        format_humidity(line, sizeof(line), r.hum_x100);
        ssd1306_text(0, 32, line);
        snprintf(line, sizeof(line), "P %u.%u", r.press_x10 / 10,
                 (unsigned)(r.press_x10 % 10));
        ssd1306_text(0, 42, line);
        snprintf(line, sizeof(line), "%d/%u", history_index + 1,
                 (unsigned)history_count());
        ssd1306_text(90, 42, line);
    }
}

static void display_interval(void)
{
    char line[32];
    ssd1306_clear();
    ssd1306_text(0, 0, "INTERVAL");
    format_interval(line, sizeof(line));
    ssd1306_text(20, 24, line);
}

static void display_time(void)
{
    char line[32];
    static const char *names[] = {"YEAR", "MONTH", "DAY", "HOUR", "MINUTE", "SECOND"};
    ssd1306_clear();
    ssd1306_text(0, 0, "SET TIME");
    ssd1306_text(0, 16, names[time_field]);
    snprintf(line, sizeof(line), "%04d-%02d-%02d",
             edit_tm.tm_year + 1900, edit_tm.tm_mon + 1, edit_tm.tm_mday);
    ssd1306_text(0, 28, line);
    snprintf(line, sizeof(line), "%02d:%02d:%02d",
             edit_tm.tm_hour, edit_tm.tm_min, edit_tm.tm_sec);
    ssd1306_text(0, 40, line);
}

static void display_clear(void)
{
    ssd1306_clear();
    ssd1306_text(0, 0, "CLEAR LOG");
    ssd1306_text(30, 24, "YES");
    ssd1306_text(72, 24, "NO");
    ssd1306_text(clear_yes ? 18 : 60, 24, ">");
}

static void display(void)
{
    switch (ui_mode) {
        case UI_BROWSE: display_main(); break;
        case UI_HIST: display_history(); break;
        case UI_INTERVAL: display_interval(); break;
        case UI_TIME: display_time(); break;
        case UI_CLEAR: display_clear(); break;
    }
    if (ui_mode == UI_BROWSE) {
        char bottom[24];
        snprintf(bottom, sizeof(bottom), "> %s", menu_names[menu_index]);
        ssd1306_text(0, 56, bottom);
    }
    ssd1306_flush(oled_dev);
}

static void handle_encoder(void)
{
    encoder_event_t event = encoder_poll();
    if (event == ENC_NONE) return;
    last_activity_us = esp_timer_get_time();

    if (ui_mode == UI_BROWSE) {
        if (event == ENC_CW) menu_index = (menu_index + 1) % MENU_COUNT;
        if (event == ENC_CCW) menu_index = (menu_index - 1 + MENU_COUNT) % MENU_COUNT;
        if (event == ENC_PRESS) {
            switch (menu_index) {
                case 0: break;
                case 1: history_index = 0; ui_mode = UI_HIST; break;
                case 2: ui_mode = UI_INTERVAL; break;
                case 3:
                    edit_tm = rtc_ok ? current_tm : (struct tm){.tm_year=126,.tm_mon=10,.tm_mday=30,.tm_hour=0};
                    time_field = 0;
                    ui_mode = UI_TIME;
                    break;
                case 4: clear_yes = false; ui_mode = UI_CLEAR; break;
            }
        }
    } else if (ui_mode == UI_HIST) {
        if (event == ENC_CW && history_index + 1 < (int)history_count()) history_index++;
        if (event == ENC_CCW && history_index > 0) history_index--;
        if (event == ENC_PRESS) ui_mode = UI_BROWSE;
    } else if (ui_mode == UI_INTERVAL) {
        if (event == ENC_CW) interval_index = (interval_index + 1) % INTERVAL_COUNT;
        if (event == ENC_CCW) interval_index = (interval_index - 1 + INTERVAL_COUNT) % INTERVAL_COUNT;
        if (event == ENC_PRESS) {
            log_interval_s = interval_values[interval_index];
            last_log_us = esp_timer_get_time();
            ui_mode = UI_BROWSE;
        }
    } else if (ui_mode == UI_TIME) {
        if (event == ENC_CW || event == ENC_CCW) {
            int step = event == ENC_CW ? 1 : -1;
            switch (time_field) {
                case 0: edit_tm.tm_year += step; break;
                case 1: edit_tm.tm_mon = (edit_tm.tm_mon + step + 12) % 12; break;
                case 2:
                    edit_tm.tm_mday += step;
                    if (edit_tm.tm_mday < 1) edit_tm.tm_mday = 31;
                    if (edit_tm.tm_mday > 31) edit_tm.tm_mday = 1;
                    break;
                case 3: edit_tm.tm_hour = (edit_tm.tm_hour + step + 24) % 24; break;
                case 4: edit_tm.tm_min = (edit_tm.tm_min + step + 60) % 60; break;
                case 5: edit_tm.tm_sec = (edit_tm.tm_sec + step + 60) % 60; break;
            }
        }
        if (event == ENC_PRESS) {
            time_field++;
            if (time_field >= 6) {
                edit_tm.tm_isdst = -1;
                mktime(&edit_tm);
                ds1307_write(rtc_dev, &edit_tm);
                ui_mode = UI_BROWSE;
            }
        }
    } else if (ui_mode == UI_CLEAR) {
        if (event == ENC_CW || event == ENC_CCW) clear_yes = !clear_yes;
        if (event == ENC_PRESS) {
            if (clear_yes) history_clear();
            ui_mode = UI_BROWSE;
        }
    }
}

void app_main(void)
{
    history_init(HISTORY_CAPACITY);
    encoder_init();
    last_activity_us = esp_timer_get_time();

    ESP_ERROR_CHECK(i2c_bus_init(&i2c_bus));
    i2c_device_config_t oled_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = OLED_ADDR,
        .scl_speed_hz = 400000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(i2c_bus, &oled_cfg, &oled_dev));
    ESP_ERROR_CHECK(ssd1306_init(oled_dev));
    ESP_ERROR_CHECK(ds1307_init(i2c_bus, &rtc_dev));

    bme_ok = init_bme() == ESP_OK;
    if (!bme_ok) ESP_LOGE(TAG, "SENSOR ERROR");

    uart_cmd_init();
    read_sensors();
    add_log();
    last_log_us = esp_timer_get_time();

    uart_context_t uart_context = {
        .rtc = rtc_dev,
        .sensor_ok = bme_ok,
        .temp_x100 = current_temp,
        .hum_x100 = current_hum,
        .press_x10 = current_press,
    };
    int64_t last_read_us = esp_timer_get_time();

    while (true) {
        int64_t now = esp_timer_get_time();
        if (now - last_read_us >= 1000000) {
            read_sensors();
            uart_context.sensor_ok = bme_ok;
            uart_context.temp_x100 = current_temp;
            uart_context.hum_x100 = current_hum;
            uart_context.press_x10 = current_press;
            last_read_us = now;
        }
        if (now - last_log_us >= (int64_t)log_interval_s * 1000000LL) {
            add_log();
            last_log_us = now;
        }

        handle_encoder();
        uart_cmd_poll(&uart_context);
        if (ui_mode != UI_BROWSE &&
            esp_timer_get_time() - last_activity_us >= UI_TIMEOUT_US) {
            ui_mode = UI_BROWSE;
        }

        display();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
