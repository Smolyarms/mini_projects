#include "history.h"

#include <stdlib.h>
#include <string.h>

static record_t *records;
static size_t capacity;
static size_t count;
static size_t next;

void history_init(size_t wanted_capacity)
{
    if (records) free(records);
    capacity = wanted_capacity;
    records = (record_t *)calloc(capacity, sizeof(record_t));
    count = 0;
    next = 0;
}

void history_clear(void)
{
    count = 0;
    next = 0;
    if (records) memset(records, 0, capacity * sizeof(record_t));
}

bool history_add(const record_t *record)
{
    if (!records || !record) return false;
    records[next] = *record;
    next = (next + 1) % capacity;
    if (count < capacity) count++;
    return true;
}

size_t history_count(void)
{
    return count;
}

bool history_get(size_t newest_index, record_t *record)
{
    if (!records || !record || newest_index >= count) return false;
    size_t index;
    if (count < capacity) {
        index = (count - 1 - newest_index) % capacity;
    } else {
        index = (next + capacity - 1 - newest_index) % capacity;
    }
    *record = records[index];
    return true;
}
