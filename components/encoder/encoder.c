#include "encoder.h"

#include "driver/gpio.h"
#include "esp_timer.h"

#define ENC_A GPIO_NUM_4
#define ENC_B GPIO_NUM_5
#define ENC_SW GPIO_NUM_6

static int stable_sw;
static int candidate_sw;
static int64_t candidate_since;
static int last_a;
static int last_b;
static bool step_authorized;
static int current_direction;

void encoder_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << ENC_A) | (1ULL << ENC_B) | (1ULL << ENC_SW),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
    last_a = gpio_get_level(ENC_A);
    last_b = gpio_get_level(ENC_B);
    stable_sw = candidate_sw = gpio_get_level(ENC_SW);
    candidate_since = esp_timer_get_time();
    step_authorized = false;
    current_direction = 0;
}

encoder_event_t encoder_poll(void)
{
    int a = gpio_get_level(ENC_A);
    int b = gpio_get_level(ENC_B);
    encoder_event_t event = ENC_NONE;

    if (!step_authorized && (a == 0 || b == 0)) {
        step_authorized = true;
        if (a == 0 && last_a == 1) {
            current_direction = b == 0 ? 1 : -1;
        } else if (b == 0 && last_b == 1) {
            current_direction = a == 0 ? -1 : 1;
        }
    }

    if (step_authorized && a == 1 && b == 1) {
        step_authorized = false;
        event = current_direction > 0 ? ENC_CCW :
                current_direction < 0 ? ENC_CW : ENC_NONE;
        current_direction = 0;
    }

    last_a = a;
    last_b = b;

    int sw = gpio_get_level(ENC_SW);
    if (sw != candidate_sw) {
        candidate_sw = sw;
        candidate_since = esp_timer_get_time();
    } else if (candidate_sw != stable_sw &&
               esp_timer_get_time() - candidate_since >= 30000) {
        stable_sw = candidate_sw;
        if (stable_sw == 0) event = ENC_PRESS;
    }
    return event;
}
