#include "app/white_led.h"

#include "board.h"

#ifdef WHITE_LED_PIN

#include "hardware/gpio.h"

static volatile bool s_on = false;

void white_led_init() {
    gpio_config(WHITE_LED_PIN, GPIO_OUT);
    white_led_set(false);
}

void white_led_set(const bool on) {
    s_on = on;
    gpio_put(WHITE_LED_PIN, on != (WHITE_LED_PIN_INVERTED != 0));
}

bool white_led_is_on() { return s_on; }

#else

void white_led_init() {}

void white_led_set(bool) {}

bool white_led_is_on() { return false; }

#endif // WHITE_LED_PIN
