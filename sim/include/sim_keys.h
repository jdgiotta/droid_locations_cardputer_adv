#pragma once

/*
 * Emulated GPIO numbers the SDL window maps PC keys onto (see sdl_main.cpp).
 * M5GFX's SDL panel drives these pins low while the key is held.
 */
enum SimKeyPin : unsigned {
    SIM_PIN_ENTER = 100,
    SIM_PIN_BACK = 101, /* Backspace / Esc / ` */
    SIM_PIN_UP = 102,   /* ; */
    SIM_PIN_DOWN = 103, /* . */
    SIM_PIN_SPACE = 104,
    SIM_PIN_OPT = 105,  /* Tab */
    SIM_PIN_VOL_UP = 106,   /* = / + */
    SIM_PIN_VOL_DOWN = 107, /* - */
    SIM_PIN_LEFT = 108,     /* , */
    SIM_PIN_RIGHT = 109,    /* / */
    SIM_PIN_DIGIT1 = 110, /* 1..9 -> 110..118 */

    /* M5GFX maps the arrow keys to these pins by default */
    SIM_PIN_ARROW_UP = 36,
    SIM_PIN_ARROW_DOWN = 38,
    SIM_PIN_ARROW_LEFT = 39,
    SIM_PIN_ARROW_RIGHT = 37,
};
