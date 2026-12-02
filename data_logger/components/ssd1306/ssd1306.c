#include "ssd1306.h"

#include <string.h>
#include <stdbool.h>
#include "esp_err.h"

static uint8_t frame[128 * 8];

static const uint8_t font5x7[][5] = {
    {0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x5f,0x00,0x00},
    {0x00,0x07,0x00,0x07,0x00}, {0x14,0x7f,0x14,0x7f,0x14},
    {0x24,0x2a,0x7f,0x2a,0x12}, {0x23,0x13,0x08,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50}, {0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1c,0x22,0x41,0x00}, {0x00,0x41,0x22,0x1c,0x00},
    {0x14,0x08,0x3e,0x08,0x14}, {0x08,0x08,0x3e,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00}, {0x08,0x08,0x08,0x08,0x08},
    {0x00,0x60,0x60,0x00,0x00}, {0x20,0x10,0x08,0x04,0x02},
};

static const uint8_t font_digits[][5] = {
    {0x3e,0x51,0x49,0x45,0x3e}, {0x00,0x42,0x7f,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4b,0x31},
    {0x18,0x14,0x12,0x7f,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3c,0x4a,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x29,0x19,0x06},
};

static uint8_t letters[26][5];
static bool letters_ready;

static void init_letters(void)
{
    if (letters_ready) return;
    memset(letters, 0, sizeof(letters));
    /* Patterns for all menu/status characters used by the application. */
    const char names[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    for (int i = 0; i < 26; i++) {
        switch (names[i]) {
            case 'A': { uint8_t v[] = {0x7e,0x11,0x11,0x11,0x7e}; memcpy(letters[i],v,5); break; }
            case 'B': { uint8_t v[] = {0x7f,0x49,0x49,0x49,0x36}; memcpy(letters[i],v,5); break; }
            case 'C': { uint8_t v[] = {0x3e,0x41,0x41,0x41,0x22}; memcpy(letters[i],v,5); break; }
            case 'D': { uint8_t v[] = {0x7f,0x41,0x41,0x22,0x1c}; memcpy(letters[i],v,5); break; }
            case 'E': { uint8_t v[] = {0x7f,0x49,0x49,0x49,0x41}; memcpy(letters[i],v,5); break; }
            case 'F': { uint8_t v[] = {0x7f,0x09,0x09,0x09,0x01}; memcpy(letters[i],v,5); break; }
            case 'G': { uint8_t v[] = {0x3e,0x41,0x49,0x49,0x7a}; memcpy(letters[i],v,5); break; }
            case 'H': { uint8_t v[] = {0x7f,0x08,0x08,0x08,0x7f}; memcpy(letters[i],v,5); break; }
            case 'I': { uint8_t v[] = {0x41,0x41,0x7f,0x41,0x41}; memcpy(letters[i],v,5); break; }
            case 'J': { uint8_t v[] = {0x20,0x40,0x41,0x3f,0x01}; memcpy(letters[i],v,5); break; }
            case 'K': { uint8_t v[] = {0x7f,0x08,0x14,0x22,0x41}; memcpy(letters[i],v,5); break; }
            case 'L': { uint8_t v[] = {0x7f,0x40,0x40,0x40,0x40}; memcpy(letters[i],v,5); break; }
            case 'M': { uint8_t v[] = {0x7f,0x02,0x0c,0x02,0x7f}; memcpy(letters[i],v,5); break; }
            case 'N': { uint8_t v[] = {0x7f,0x04,0x08,0x10,0x7f}; memcpy(letters[i],v,5); break; }
            case 'O': { uint8_t v[] = {0x3e,0x41,0x41,0x41,0x3e}; memcpy(letters[i],v,5); break; }
            case 'P': { uint8_t v[] = {0x7f,0x09,0x09,0x09,0x06}; memcpy(letters[i],v,5); break; }
            case 'Q': { uint8_t v[] = {0x3e,0x41,0x51,0x21,0x5e}; memcpy(letters[i],v,5); break; }
            case 'R': { uint8_t v[] = {0x7f,0x09,0x19,0x29,0x46}; memcpy(letters[i],v,5); break; }
            case 'S': { uint8_t v[] = {0x46,0x49,0x49,0x49,0x31}; memcpy(letters[i],v,5); break; }
            case 'T': { uint8_t v[] = {0x01,0x01,0x7f,0x01,0x01}; memcpy(letters[i],v,5); break; }
            case 'U': { uint8_t v[] = {0x3f,0x40,0x40,0x40,0x3f}; memcpy(letters[i],v,5); break; }
            case 'V': { uint8_t v[] = {0x1f,0x20,0x40,0x20,0x1f}; memcpy(letters[i],v,5); break; }
            case 'W': { uint8_t v[] = {0x7f,0x20,0x18,0x20,0x7f}; memcpy(letters[i],v,5); break; }
            case 'X': { uint8_t v[] = {0x63,0x14,0x08,0x14,0x63}; memcpy(letters[i],v,5); break; }
            case 'Y': { uint8_t v[] = {0x03,0x04,0x78,0x04,0x03}; memcpy(letters[i],v,5); break; }
            case 'Z': { uint8_t v[] = {0x61,0x51,0x49,0x45,0x43}; memcpy(letters[i],v,5); break; }
        }
    }
    letters_ready = true;
}

static void pixel(uint8_t x, uint8_t y)
{
    if (x < 128 && y < 64) frame[y / 8 * 128 + x] |= (uint8_t)(1U << (y & 7));
}

void ssd1306_clear(void)
{
    memset(frame, 0, sizeof(frame));
}

static void draw_char(uint8_t x, uint8_t y, char c)
{
    const uint8_t *g;
    if (c >= '0' && c <= '9') {
        g = font_digits[c - '0'];
    } else if (c >= 'A' && c <= 'Z') {
        init_letters();
        g = letters[c - 'A'];
    } else if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
        init_letters();
        g = letters[c - 'A'];
    } else {
        g = font5x7[0];
    }

    for (uint8_t col = 0; col < 5; col++) {
        for (uint8_t row = 0; row < 7; row++) {
            if (g[col] & (1U << row)) pixel((uint8_t)(x + col), (uint8_t)(y + row));
        }
    }
}

void ssd1306_text(uint8_t x, uint8_t y, const char *text)
{
    if (!text) return;
    while (*text && x < 128) {
        char c = *text++;
        if (c == ':' ) {
            for (uint8_t r = 1; r < 6; r += 3) pixel((uint8_t)x, (uint8_t)(y + r));
        } else if (c == '.' ) {
            pixel((uint8_t)x, (uint8_t)(y + 6));
        } else if (c == '(' || c == ')') {
            static const uint8_t left_parenthesis[5] = {
                0x00, 0x41, 0x22, 0x1c, 0x00
            };
            static const uint8_t right_parenthesis[5] = {
                0x00, 0x1c, 0x22, 0x41, 0x00
            };
            const uint8_t *parenthesis =
                c == '(' ? left_parenthesis : right_parenthesis;
            for (uint8_t col = 0; col < 5; col++) {
                for (uint8_t row = 0; row < 7; row++) {
                    if (parenthesis[col] & (1U << row)) {
                        pixel((uint8_t)(x + col), (uint8_t)(y + row));
                    }
                }
            }
        } else if (c == '-' ) {
            for (uint8_t r = 0; r < 5; r++) pixel((uint8_t)(x + r), (uint8_t)(y + 3));
        } else if (c == '%' ) {
            static const uint8_t percent[5] = {
                0x23, 0x13, 0x08, 0x64, 0x62
            };
            for (uint8_t col = 0; col < 5; col++) {
                for (uint8_t row = 0; row < 7; row++) {
                    if (percent[col] & (1U << row)) {
                        pixel((uint8_t)(x + col), (uint8_t)(y + row));
                    }
                }
            }
        } else if (c == '^') {
            static const uint8_t degree[5] = {
                0x02, 0x05, 0x3A, 0x44, 0x44
            };
            for (uint8_t col = 0; col < 5; col++) {
                for (uint8_t row = 0; row < 7; row++) {
                    if (degree[col] & (1U << row)) {
                        pixel((uint8_t)(x + col), (uint8_t)(y + row));
                    }
                }
            }
        } else if (c == '>') {
            static const uint8_t right_arrow[5] = {
                0x41, 0x22, 0x14, 0x08, 0x00
            };
            for (uint8_t col = 0; col < 5; col++) {
                for (uint8_t row = 0; row < 7; row++) {
                    if (right_arrow[col] & (1U << row)) {
                        pixel((uint8_t)(x + col), (uint8_t)(y + row));
                    }
                }
            }
        } else if (c != ' ') {
            draw_char(x, y, c);
        }
        x = (uint8_t)(x + 6);
    }
}

void ssd1306_invert_text(uint8_t x, uint8_t y, uint8_t width,
                         const char *text)
{
    (void)text;
    for (uint8_t xx = x; xx < 128 && xx < x + width; xx++) {
        for (uint8_t yy = y; yy < y + 8 && yy < 64; yy++) {
            frame[(yy / 8) * 128 + xx] ^= (uint8_t)(1U << (yy & 7));
        }
    }
}

esp_err_t ssd1306_init(i2c_master_dev_handle_t dev)
{
    static const uint8_t init_seq[] = {
        0x00, 0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00,
        0x40, 0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8,
        0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40,
        0xA4, 0xA6, 0xAF
    };
    esp_err_t err = i2c_master_transmit(dev, init_seq, sizeof(init_seq), 100);
    if (err == ESP_OK) ssd1306_clear();
    return err;
}

void ssd1306_flush(i2c_master_dev_handle_t dev)
{
    uint8_t page[129];
    page[0] = 0x40;
    for (uint8_t page_num = 0; page_num < 8; page_num++) {
        uint8_t cmd[] = {0x00, 0xB0 | page_num, 0x00, 0x10};
        i2c_master_transmit(dev, cmd, sizeof(cmd), 100);
        memcpy(&page[1], &frame[page_num * 128], 128);
        i2c_master_transmit(dev, page, sizeof(page), 100);
    }
}
