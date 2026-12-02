#include "uart_cmd.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "driver/uart.h"

#define UART_PORT UART_NUM_0
#define UART_BUF 256

static char line[UART_BUF];
static size_t line_len;

static void strip(char *text)
{
    char *end = text + strlen(text);
    while (end > text && (end[-1] == '\r' || end[-1] == '\n' ||
                          end[-1] == ' ' || end[-1] == '\t')) --end;
    *end = '\0';
}

esp_err_t uart_cmd_init(void)
{
    uart_config_t cfg = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    esp_err_t err = uart_param_config(UART_PORT, &cfg);
    if (err == ESP_OK) err = uart_set_pin(UART_PORT, 43, 44,
                                           UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err == ESP_OK) err = uart_driver_install(UART_PORT, 1024, 1024, 0, NULL, 0);
    return err;
}

static void execute(char *cmd, uart_context_t *context)
{
    strip(cmd);
    if (strcmp(cmd, "HELP") == 0) {
        printf("HELP\nGET\nSET YYYY-MM-DD HH:MM:SS\nDUMP\nCLEAR\n");
    } else if (strcmp(cmd, "GET") == 0) {
        struct tm now;
        esp_err_t rtc = ds1307_read(context->rtc, &now);
        if (rtc == ESP_OK) {
            char date[32];
            strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", &now);
            printf("time=%s sensor_ok=%d temp_C=%s%u.%02u hum_pct=%u.%02u press_hPa=%u.%u\n",
                   date, context->sensor_ok,
                   context->temp_x100 < 0 ? "-" : "",
                   (unsigned)(abs(context->temp_x100) / 100),
                   (unsigned)(abs(context->temp_x100) % 100),
                   context->hum_x100 / 100, (unsigned)(context->hum_x100 % 100),
                   context->press_x10 / 10, (unsigned)(context->press_x10 % 10));
        } else {
            printf("time=ERROR sensor_ok=%d\n", context->sensor_ok);
        }
    } else if (strncmp(cmd, "SET ", 4) == 0) {
        int y, mo, d, h, mi, s;
        if (sscanf(cmd + 4, "%d-%d-%d %d:%d:%d",
                   &y, &mo, &d, &h, &mi, &s) == 6) {
            struct tm t = {0};
            t.tm_year = y - 1900;
            t.tm_mon = mo - 1;
            t.tm_mday = d;
            t.tm_hour = h;
            t.tm_min = mi;
            t.tm_sec = s;
            t.tm_isdst = -1;
            mktime(&t);
            esp_err_t err = ds1307_write(context->rtc, &t);
            printf(err == ESP_OK ? "OK\n" : "RTC ERROR\n");
        } else {
            printf("FORMAT ERROR\n");
        }
    } else if (strcmp(cmd, "DUMP") == 0) {
        printf("idx,timestamp,datetime,temp_C,hum_pct,press_hPa\n");
        size_t count = history_count();
        for (size_t i = 0; i < count; i++) {
            record_t r;
            if (!history_get(count - 1 - i, &r)) continue;
            char date[32] = "UNKNOWN";
            if (r.timestamp) {
                time_t value = (time_t)r.timestamp;
                struct tm *tm = gmtime(&value);
                if (tm) strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", tm);
            }
            printf("%u,%u,%s,%s%u.%02u,%u.%02u,%u.%u\n",
                   (unsigned)i, (unsigned)r.timestamp, date,
                   r.temp_x100 < 0 ? "-" : "",
                   (unsigned)(abs(r.temp_x100) / 100),
                   (unsigned)(abs(r.temp_x100) % 100),
                   r.hum_x100 / 100, (unsigned)(r.hum_x100 % 100),
                   r.press_x10 / 10, (unsigned)(r.press_x10 % 10));
        }
    } else if (strcmp(cmd, "CLEAR") == 0) {
        history_clear();
        printf("OK\n");
    } else {
        printf("UNKNOWN COMMAND\n");
    }
}

void uart_cmd_poll(uart_context_t *context)
{
    uint8_t buf[UART_BUF];
    int len = uart_read_bytes(UART_PORT, buf, sizeof(buf), 0);
    for (int i = 0; i < len; i++) {
        char c = (char)buf[i];
        if (c == '\r' || c == '\n') {
            if (line_len) {
                line[line_len] = '\0';
                execute(line, context);
                line_len = 0;
            }
        } else if (line_len + 1 < sizeof(line)) {
            line[line_len++] = (char)toupper((unsigned char)c);
        }
    }
}
