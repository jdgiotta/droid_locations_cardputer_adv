/*
 * Desktop simulator entry point (PlatformIO env `native`).
 * Opens an SDL window via M5GFX and runs src/main.cpp's setup()/loop().
 */
#include <M5GFX.h>

#include "sim_keys.h"

void setup(void);
void loop(void);

static int user_func(bool* running) {
    setup();
    do {
        loop();
    } while(*running);
    return 0;
}

int main(int, char**) {
    using lgfx::Panel_sdl;

    /* window shortcuts (scale 1-6, rotate R/L) need Ctrl so they don't eat app keys */
    Panel_sdl::setShortcutKeymod(KMOD_LCTRL);

    Panel_sdl::addKeyCodeMapping(SDLK_RETURN, SIM_PIN_ENTER);
    Panel_sdl::addKeyCodeMapping(SDLK_KP_ENTER, SIM_PIN_ENTER);
    Panel_sdl::addKeyCodeMapping(SDLK_BACKSPACE, SIM_PIN_BACK);
    Panel_sdl::addKeyCodeMapping(SDLK_ESCAPE, SIM_PIN_BACK);
    Panel_sdl::addKeyCodeMapping(SDLK_BACKQUOTE, SIM_PIN_BACK);
    Panel_sdl::addKeyCodeMapping(SDLK_SEMICOLON, SIM_PIN_UP);
    Panel_sdl::addKeyCodeMapping(SDLK_PERIOD, SIM_PIN_DOWN);
    Panel_sdl::addKeyCodeMapping(SDLK_SPACE, SIM_PIN_SPACE);
    Panel_sdl::addKeyCodeMapping(SDLK_TAB, SIM_PIN_OPT);
    Panel_sdl::addKeyCodeMapping(SDLK_COMMA, SIM_PIN_LEFT);
    Panel_sdl::addKeyCodeMapping(SDLK_SLASH, SIM_PIN_RIGHT);
    Panel_sdl::addKeyCodeMapping(SDLK_EQUALS, SIM_PIN_VOL_UP);
    Panel_sdl::addKeyCodeMapping(SDLK_PLUS, SIM_PIN_VOL_UP);
    Panel_sdl::addKeyCodeMapping(SDLK_KP_PLUS, SIM_PIN_VOL_UP);
    Panel_sdl::addKeyCodeMapping(SDLK_MINUS, SIM_PIN_VOL_DOWN);
    Panel_sdl::addKeyCodeMapping(SDLK_KP_MINUS, SIM_PIN_VOL_DOWN);
    for(int d = 0; d < 9; d++) {
        Panel_sdl::addKeyCodeMapping((SDL_KeyCode)(SDLK_1 + d), SIM_PIN_DIGIT1 + d);
    }

    return Panel_sdl::main(user_func, 128);
}
