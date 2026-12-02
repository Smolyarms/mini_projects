#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct __attribute__((packed)) {
    uint32_t timestamp;
    int16_t temp_x100;
    uint16_t hum_x100;
    uint16_t press_x10;
} record_t;

void history_init(size_t capacity);
void history_clear(void);
bool history_add(const record_t *record);
size_t history_count(void);
bool history_get(size_t newest_index, record_t *record);
