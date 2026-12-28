#pragma once

// The white LEDs, on WHITE_LED_PIN. A board without the pin has none: they are never on.

// Turns them off. Call it once at boot.
void white_led_init();

void white_led_set(bool on);
bool white_led_is_on();
