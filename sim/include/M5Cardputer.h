#pragma once

/*
 * Desktop-simulator stand-in for the M5Cardputer library.
 * Only compiled in the `native` PlatformIO env (sim/include is on its
 * include path ahead of the real libraries). Provides just the API that
 * src/main.cpp uses, backed by M5Unified's SDL support and the PC keyboard.
 */

#include <M5Unified.h>

#include <cstdint>
#include <cstdlib>
#include <vector>

#include "sim_keys.h"

/* Arduino / ESP-IDF helpers main.cpp relies on */
using lgfx::delay;
using lgfx::millis;
inline uint32_t esp_random() { return ((uint32_t)rand() << 16) ^ (uint32_t)rand(); }

class SimKeyboard {
public:
    struct KeysState {
        std::vector<char> word;
        bool enter = false;
        bool del = false;
        bool space = false;
        bool opt = false;
    };

    void update() {
        KeysState s;
        auto down = [](unsigned pin) { return !lgfx::gpio_in(pin); }; /* active low */

        if(down(SIM_PIN_ENTER)) s.enter = true;
        if(down(SIM_PIN_BACK)) s.del = true;
        if(down(SIM_PIN_UP) || down(SIM_PIN_ARROW_UP)) s.word.push_back(';');
        if(down(SIM_PIN_DOWN) || down(SIM_PIN_ARROW_DOWN)) s.word.push_back('.');
        if(down(SIM_PIN_OPT)) s.opt = true;
        if(down(SIM_PIN_LEFT) || down(SIM_PIN_ARROW_LEFT)) s.word.push_back(',');
        if(down(SIM_PIN_RIGHT) || down(SIM_PIN_ARROW_RIGHT)) s.word.push_back('/');
        if(down(SIM_PIN_VOL_UP)) s.word.push_back('=');
        if(down(SIM_PIN_VOL_DOWN)) s.word.push_back('-');
        if(down(SIM_PIN_SPACE)) {
            s.space = true;
            s.word.push_back(' ');
        }
        for(int d = 0; d < 9; d++) {
            if(down(SIM_PIN_DIGIT1 + d)) s.word.push_back('1' + d);
        }

        bool pressed = s.enter || s.del || s.space || s.opt || !s.word.empty();
        _changed = (s.word != _state.word) || s.enter != _state.enter || s.del != _state.del ||
                   s.space != _state.space || s.opt != _state.opt;
        _pressed = pressed;
        _state = s;
    }

    bool isChange() const { return _changed; }
    bool isPressed() const { return _pressed; }
    KeysState keysState() const { return _state; }

private:
    KeysState _state;
    bool _changed = false;
    bool _pressed = false;
};

class SimCardputer {
public:
    M5GFX& Display = M5.Display;
    SimKeyboard Keyboard;

    void begin(m5::M5Unified::config_t cfg, bool /*enableKeyboard*/ = true) { M5.begin(cfg); }
    void update() {
        M5.update();
        Keyboard.update();
    }
};

inline SimCardputer M5Cardputer;
