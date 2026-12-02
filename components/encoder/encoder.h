#pragma once

#include <stdbool.h>

typedef enum { ENC_NONE, ENC_CW, ENC_CCW, ENC_PRESS } encoder_event_t;

void encoder_init(void);
encoder_event_t encoder_poll(void);
