#pragma once

/*
 * Pure (hardware-free) app logic, kept separate from main.cpp so it can be
 * unit tested on the PC: `pio test -e test`.
 */

#include <stddef.h>
#include <stdint.h>

/* ---------- input ---------- */
struct Keys {
    bool any = false;
    bool up = false;
    bool down = false;
    bool left = false;  /* , */
    bool right = false; /* / */
    bool enter = false;
    bool back = false;
    bool opt = false;
    bool space = false;
    bool volUp = false;   /* + (= key, with or without shift) */
    bool volDown = false; /* - (with or without shift) */
    int digit = -1; /* 0-based index for keys 1..9, -1 if none */
};

/* Turn one keyboard state (characters held + Enter/Del flags) into actions. */
template <typename CharRange>
inline Keys decodeKeys(const CharRange& word, bool enter, bool del, bool opt = false) {
    Keys k;
    k.any = true;
    k.enter = enter;
    k.back = del; /* backspace */
    k.opt = opt;
    for(char c : word) {
        if(c == ';')
            k.up = true;
        else if(c == '.')
            k.down = true;
        else if(c == ',')
            k.left = true;
        else if(c == '/')
            k.right = true;
        else if(c == '`')
            k.back = true; /* esc key */
        else if(c == ' ')
            k.space = true;
        else if(c == '=' || c == '+')
            k.volUp = true;
        else if(c == '-' || c == '_')
            k.volDown = true;
        else if(c >= '1' && c <= '9')
            k.digit = c - '1';
    }
    return k;
}

/* ---------- menu ---------- */
/* First visible row so that `selected` is on screen, scrolling minimally. */
inline size_t scrollTopFor(size_t selected, size_t top, size_t visibleRows) {
    if(selected < top) return selected;
    if(selected >= top + visibleRows) return selected - visibleRows + 1;
    return top;
}

/* Horizontal scroll (px) for a name `overflow` px wider than its column:
 * holds at the start, scrolls ~33 px/s, holds at the end, repeats. */
inline int marqueeOffset(int overflow, uint32_t elapsedMs) {
    if(overflow <= 0) return 0;
    const int pause = 40;
    int cycle = overflow + 2 * pause;
    int off = (int)((elapsedMs / 30) % (uint32_t)cycle) - pause;
    if(off < 0) off = 0;
    if(off > overflow) off = overflow;
    return off;
}

/* ---------- colour / animation ---------- */
inline int clampLevel(int level) { return level < 0 ? 0 : (level > 255 ? 255 : level); }

/* Scale an 8-bit colour channel by level/255 (level clamped to 0..255). */
inline uint8_t scaleChannel(uint8_t c, int level) { return (uint8_t)(c * clampLevel(level) / 255); }

/* 0..31..0 triangle wave over 64 steps, used for pulsing glows. */
inline int triangle64(uint32_t step) {
    int p = (int)(step % 64);
    return p < 32 ? p : 63 - p;
}

/* Blend one RGB565 pixel toward white: level 0 = unchanged, 255 = white. */
inline uint16_t blendToWhite565(uint16_t v, int level) {
    level = clampLevel(level);
    int r = v >> 11, g = (v >> 5) & 0x3F, b = v & 0x1F;
    r += ((31 - r) * level) >> 8;
    g += ((63 - g) * level) >> 8;
    b += ((31 - b) * level) >> 8;
    if(level == 255) return 0xFFFF; /* >>8 stops one short of full white */
    return (uint16_t)((r << 11) | (g << 5) | b);
}

/* ---------- volume ---------- */
static const int VOLUME_LEVELS = 10; /* 0 = mute .. 10 = max */

/* Step the volume level by `delta`, clamped to 0..VOLUME_LEVELS. */
inline int stepVolume(int level, int delta) {
    int v = level + delta;
    return v < 0 ? 0 : (v > VOLUME_LEVELS ? VOLUME_LEVELS : v);
}

/* Speaker volume (0-255) for a 0..VOLUME_LEVELS level. */
inline uint8_t speakerVolume(int level) {
    if(level <= 0) return 0;
    if(level >= VOLUME_LEVELS) return 255;
    return (uint8_t)(level * 255 / VOLUME_LEVELS);
}

/* ---------- battery ---------- */
/* Pixels of a `width`-px battery gauge to fill for a 0..100 level.
 * Unknown (negative) levels draw empty; any charge shows at least 1 px. */
inline int batteryFillPx(int level, int width) {
    if(level <= 0 || width <= 0) return 0;
    if(level >= 100) return width;
    int px = level * width / 100;
    return px < 1 ? 1 : px;
}

enum BatteryTier { BATTERY_UNKNOWN, BATTERY_LOW, BATTERY_MID, BATTERY_OK };

/* Colour band for the gauge: low < 20%, mid < 50%, otherwise ok. */
inline BatteryTier batteryTier(int level) {
    if(level < 0) return BATTERY_UNKNOWN;
    if(level < 20) return BATTERY_LOW;
    if(level < 50) return BATTERY_MID;
    return BATTERY_OK;
}
