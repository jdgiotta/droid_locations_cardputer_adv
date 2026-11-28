#include <M5Cardputer.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <string>

#include "app_logic.h"
#include "beacon_data.h"
#include "probe_droid_sound.h"
#include "version.h"

/* ---------- config ---------- */
static const int SPLASH_STARS = 45;
static const int SPLASH_WAVES = 3;
static const int SPLASH_WAVE_MIN = 10;
static const int SPLASH_WAVE_MAX = 46;
static const int VISIBLE_ROWS = 5;
static const int ROW_H = 20;
static const int HEADER_H = 20;
static const int FOOTER_Y = HEADER_H + VISIBLE_ROWS * ROW_H; /* 120 */
static const uint32_t BATTERY_POLL_MS = 5000;

/* transmission sound looped while broadcasting */
static const uint8_t SOUND_CHANNEL = 0;
static const int DEFAULT_VOLUME_LEVEL = 6;      /* 0-10, +/- keys adjust */
static const uint32_t VOLUME_POPUP_MS = 1200;   /* how long the volume popup shows */

/* light-speed transition (splash -> menu) */
static const int WARP_STARS = 90;
static const uint32_t WARP_MS = 1100;      /* streaks accelerate */
static const uint32_t WARP_FLASH_MS = 250; /* last part of WARP_MS ramps to white */
static const uint32_t WARP_REVEAL_MS = 350; /* white fades away over the menu */

/* ---------- state ---------- */
enum Screen { SCREEN_SPLASH, SCREEN_WARP, SCREEN_MENU, SCREEN_BROADCAST, SCREEN_OPTIONS };

static M5Canvas canvas(&M5Cardputer.Display);
static Screen screen = SCREEN_SPLASH;
static uint32_t screenEnteredMs = 0;
static size_t selected = 0;
static size_t menuTop = 0;
static bool broadcasting = false;
static uint32_t counts[BEACON_COUNT] = {0}; /* per-beacon starts, session only */

/* ---------- settings (saved to NVS) ---------- */
static Preferences prefs;
static bool soundEnabled = true; /* default on */
static Screen optionsReturn = SCREEN_MENU;
static size_t optSelected = 0;
static int volumeLevel = DEFAULT_VOLUME_LEVEL;
static uint32_t volumeShownMs = 0;
static bool volumePopup = false;

/* An option is either an on/off switch (`toggle`) or a 0..VOLUME_LEVELS
 * level (`level`); exactly one of the two pointers is set. */
struct OptionItem {
    const char* label;
    const char* help;
    bool* toggle;
    int* level;
    const char* key; /* NVS key */
};
static OptionItem OPTIONS[] = {
    {"Sound", "Transmission sound while broadcasting", &soundEnabled, nullptr, "sound"},
    {"Volume", "Speaker volume (- / + on any screen)", nullptr, &volumeLevel, "volume"},
};
static const size_t OPTION_COUNT = sizeof(OPTIONS) / sizeof(OPTIONS[0]);

static void loadSettings() {
    prefs.begin("beacon", true);
    for(auto& o : OPTIONS) {
        if(o.toggle) *o.toggle = prefs.getBool(o.key, *o.toggle);
        if(o.level) *o.level = stepVolume(prefs.getUChar(o.key, (uint8_t)*o.level), 0);
    }
    prefs.end();
}

static void saveSetting(const OptionItem& o) {
    prefs.begin("beacon", false);
    if(o.toggle) prefs.putBool(o.key, *o.toggle);
    if(o.level) prefs.putUChar(o.key, (uint8_t)*o.level);
    prefs.end();
}

struct WarpStar {
    float x, y, z; /* x,y in [-1,1], z depth in (0,1] */
};
static WarpStar warpStars[WARP_STARS];
static uint32_t warpLastMs = 0;

/* ---------- sound ---------- */
static void soundStart() {
    if(!soundEnabled) return;
    /* UINT32_MAX repeats = loop until stopped */
    M5.Speaker.playRaw(PROBE_DROID_SOUND, PROBE_DROID_SOUND_LEN, PROBE_DROID_SOUND_RATE, false,
                       UINT32_MAX, SOUND_CHANNEL, true);
}

static void soundStop() { M5.Speaker.stop(SOUND_CHANNEL); }

/* ---------- BLE ---------- */
static bool beaconStart(const BeaconEntry& e) {
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->stop();

    NimBLEAdvertisementData data;
    data.addData(std::string((const char*)e.adv, e.len));

    adv->setAdvertisementData(data);
    adv->setScanResponse(false);
    adv->setAdvertisementType(BLE_GAP_CONN_MODE_NON); /* non-connectable */
    adv->setMinInterval(160);                         /* 100 ms (0.625 ms units) */
    adv->setMaxInterval(240);                         /* 150 ms */
    if(!adv->start()) return false;
    soundStart();
    return true;
}

static void beaconStop() {
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    if(adv->isAdvertising()) adv->stop();
    soundStop();
}

/* ---------- input ---------- */
static Keys readKeys() {
    if(M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
        auto st = M5Cardputer.Keyboard.keysState();
        return decodeKeys(st.word, st.enter, st.del, st.opt);
    }
    return Keys();
}

/* ---------- navigation ---------- */
static void goTo(Screen s) {
    screen = s;
    screenEnteredMs = millis();
}

static void openBeacon(size_t index) {
    selected = index;
    broadcasting = false;
    goTo(SCREEN_BROADCAST);
}

static void keepSelectionVisible() {
    menuTop = scrollTopFor(selected, menuTop, VISIBLE_ROWS);
}

/* ---------- drawing ---------- */
/* Scale an RGB colour by level/255 (used to fade waves and stars). */
static uint16_t dim(uint8_t r, uint8_t g, uint8_t b, int level) {
    return canvas.color565(scaleChannel(r, level), scaleChannel(g, level), scaleChannel(b, level));
}

static void drawStarfield(uint32_t t) {
    uint32_t seed = 0x5EED1234; /* fixed seed: same stars every frame */
    for(int i = 0; i < SPLASH_STARS; i++) {
        seed = seed * 1103515245u + 12345u;
        int x = (seed >> 8) % 240;
        seed = seed * 1103515245u + 12345u;
        int y = (seed >> 8) % 135;
        seed = seed * 1103515245u + 12345u;
        int base = 60 + (seed >> 8) % 140;

        /* slow twinkle: each star has its own phase */
        int tw = triangle64(t / 90 + i * 37);
        canvas.drawPixel(x, y, dim(200, 220, 255, base - 40 + tw * 3));
    }
}

static void drawBeaconMast(int cx, int cy, uint32_t t) {
    /* expanding signal waves on both sides of the emitter */
    for(int k = 0; k < SPLASH_WAVES; k++) {
        int span = SPLASH_WAVE_MAX - SPLASH_WAVE_MIN;
        int r = SPLASH_WAVE_MIN + (int)((t / 28 + k * span / SPLASH_WAVES) % span);
        int level = 255 - (r - SPLASH_WAVE_MIN) * 230 / span; /* fade out as it grows */
        uint16_t c = dim(0, 200, 255, level);
        canvas.drawArc(cx, cy, r, r - 2, 320, 360, c);
        canvas.drawArc(cx, cy, r, r - 2, 0, 40, c);
        canvas.drawArc(cx, cy, r, r - 2, 140, 220, c);
    }

    /* mast + base */
    uint16_t steel = canvas.color565(150, 160, 175);
    canvas.fillRect(cx - 1, cy, 3, 24, steel);
    canvas.drawLine(cx, cy + 6, cx - 9, cy + 24, steel);
    canvas.drawLine(cx, cy + 6, cx + 9, cy + 24, steel);
    canvas.drawLine(cx - 5, cy + 16, cx + 5, cy + 16, steel);
    canvas.fillRoundRect(cx - 14, cy + 24, 29, 4, 2, steel);

    /* emitter: glowing core that pulses */
    int pulse = triangle64(t / 20);
    canvas.fillCircle(cx, cy, 6, dim(0, 120, 200, 80 + pulse * 3));
    canvas.fillCircle(cx, cy, 3, canvas.color565(200, 245, 255));
}

static void drawSplash() {
    uint32_t t = millis() - screenEnteredMs;

    canvas.fillScreen(BLACK);
    drawStarfield(t);
    drawBeaconMast(120, 30, t);

    /* title with a drop shadow */
    canvas.setTextDatum(middle_center);
    canvas.setTextSize(2);
    canvas.setTextColor(canvas.color565(0, 50, 90));
    canvas.drawString("DROID BEACON", 122, 82);
    canvas.setTextColor(canvas.color565(120, 225, 255));
    canvas.drawString("DROID BEACON", 120, 80);

    canvas.drawFastHLine(60, 94, 120, canvas.color565(0, 90, 130));

    canvas.setTextSize(1);
    canvas.setTextColor(canvas.color565(255, 190, 90));
    canvas.drawString("- GALAXY'S EDGE -", 120, 104);

    /* blinking prompt */
    if((t / 550) % 2 == 0) {
        canvas.setTextColor(WHITE);
        canvas.drawString("press any key", 120, 124);
    }

    canvas.setTextDatum(bottom_right);
    canvas.setTextColor(canvas.color565(90, 110, 130));
    canvas.drawString("v" APP_VERSION, 238, 134);
}

/* Small key-cap style hint used in the footer; returns x after it. */
static int drawKeyHint(int x, int y, const char* key, const char* label) {
    int kw = canvas.textWidth(key) + 6;
    canvas.fillRoundRect(x, y - 5, kw, 11, 2, canvas.color565(40, 60, 80));
    canvas.setTextColor(canvas.color565(200, 235, 255));
    canvas.drawString(key, x + 3, y);
    x += kw + 2;
    canvas.setTextColor(canvas.color565(110, 130, 150));
    canvas.drawString(label, x, y);
    return x + canvas.textWidth(label) + 6;
}

/* Battery %, re-read every BATTERY_POLL_MS (the ADC read isn't free). */
static int batteryLevel() {
    static int level = -1;
    static uint32_t lastMs = 0;
    static bool read = false;
    uint32_t now = millis();
    if(!read || now - lastMs >= BATTERY_POLL_MS) {
        int v = M5.Power.getBatteryLevel();
        level = (v >= 0 && v <= 100) ? v : -1;
        lastMs = now;
        read = true;
    }
    return level;
}

/* Battery gauge + percentage, right-aligned at `right` on text line `y`. */
static void drawBattery(int right, int y) {
    int level = batteryLevel();

    char txt[6];
    if(level >= 0)
        snprintf(txt, sizeof(txt), "%d%%", level);
    else
        snprintf(txt, sizeof(txt), "--%%");

    uint16_t fill;
    switch(batteryTier(level)) {
    case BATTERY_LOW: fill = canvas.color565(255, 70, 50); break;
    case BATTERY_MID: fill = canvas.color565(255, 190, 90); break;
    case BATTERY_OK: fill = canvas.color565(80, 220, 120); break;
    default: fill = canvas.color565(110, 130, 150); break;
    }

    canvas.setTextDatum(middle_right);
    canvas.setTextColor(canvas.color565(200, 235, 255));
    canvas.drawString(txt, right, y);
    int textW = canvas.textWidth(txt);

    /* icon: 14x7 body + 2x3 nub, sits left of the text */
    const int bw = 14, bh = 7;
    int bx = right - textW - 4 - 2 - bw;
    int by = y - bh / 2 - 1;
    uint16_t outline = canvas.color565(110, 130, 150);
    canvas.drawRect(bx, by, bw, bh, outline);
    canvas.fillRect(bx + bw, by + 2, 2, 3, outline);
    int px = batteryFillPx(level, bw - 4);
    if(px > 0) canvas.fillRect(bx + 2, by + 2, px, bh - 4, fill);

    canvas.setTextDatum(middle_left); /* restore for the key hints */
}

/* Dark key-legend bar along the bottom of the screen, with the battery
 * gauge on the right; returns the text y for the key hints. */
static int drawFooterBar() {
    canvas.fillRect(0, FOOTER_Y, 240, 135 - FOOTER_Y, canvas.color565(8, 14, 22));
    canvas.drawFastHLine(0, FOOTER_Y, 240, canvas.color565(30, 50, 70));
    canvas.setFont(&fonts::Font0);
    canvas.setTextSize(1);
    int y = FOOTER_Y + 8;
    drawBattery(236, y);
    canvas.setTextDatum(middle_left);
    return y;
}

/* Title bar shared by the menu and options screens. */
static void drawHeader(const char* title, const char* right, uint32_t t) {
    canvas.fillRect(0, 0, 240, HEADER_H, BLACK); /* keep stars out of the title bar */
    canvas.drawFastHLine(0, HEADER_H - 1, 240, canvas.color565(0, 200, 255));

    /* mini beacon icon */
    int ix = 11, iy = HEADER_H / 2;
    int pulse = triangle64(t / 20);
    canvas.fillCircle(ix, iy, 2, canvas.color565(200, 245, 255));
    canvas.drawArc(ix, iy, 6, 5, 300, 360, dim(0, 200, 255, 120 + pulse * 4));
    canvas.drawArc(ix, iy, 6, 5, 0, 60, dim(0, 200, 255, 120 + pulse * 4));
    canvas.drawArc(ix, iy, 6, 5, 120, 240, dim(0, 200, 255, 120 + pulse * 4));

    int titleRight = 236;
    if(right) {
        canvas.setFont(&fonts::Font0);
        canvas.setTextSize(1);
        canvas.setTextDatum(middle_right);
        canvas.setTextColor(canvas.color565(255, 190, 90));
        canvas.drawString(right, 234, iy);
        titleRight = 234 - canvas.textWidth(right) - 6;
    }

    canvas.setTextDatum(middle_left);
    canvas.setFont(&fonts::FreeSansBold9pt7b);
    canvas.setTextSize(1);
    canvas.setTextColor(canvas.color565(255, 225, 0));
    canvas.setClipRect(22, 0, titleRight - 22, HEADER_H - 1); /* long beacon names */
    canvas.drawString(title, 22, iy + 1);
    canvas.clearClipRect();
}

static void drawMenu() {
    uint32_t t = millis();
    static float hlY = -1;          /* animated highlight position */
    static size_t lastTop = SIZE_MAX;
    static size_t lastSel = SIZE_MAX;
    static uint32_t selSinceMs = 0; /* when the selection last changed (marquee) */

    if(selected != lastSel) {
        lastSel = selected;
        selSinceMs = t;
    }

    canvas.fillScreen(BLACK);
    drawStarfield(t);

    char pos[12];
    snprintf(pos, sizeof(pos), "%u/%u", (unsigned)(selected + 1), (unsigned)BEACON_COUNT);
    drawHeader("SELECT BEACON", pos, t);

    /* ---- highlight (slides between rows) ---- */
    float target = HEADER_H + (float)(selected - menuTop) * ROW_H;
    if(hlY < 0 || menuTop != lastTop) hlY = target; /* snap on scroll */
    hlY += (target - hlY) * 0.4f;
    lastTop = menuTop;

    int hy = (int)(hlY + 0.5f);
    canvas.fillRect(2, hy + 1, 228, ROW_H - 2, canvas.color565(0, 55, 85));

    /* ---- rows ---- */
    const int nameX = 28, nameW = 228 - nameX - 4;
    for(int row = 0; row < VISIBLE_ROWS; row++) {
        size_t i = menuTop + row;
        if(i >= BEACON_COUNT) break;

        int y = HEADER_H + row * ROW_H;
        int cy = y + ROW_H / 2;
        bool sel = (i == selected);

        /* number badge (1-9 are hotkeys) */
        char num[4];
        snprintf(num, sizeof(num), "%u", (unsigned)(i + 1));
        canvas.setFont(&fonts::Font0);
        canvas.setTextDatum(middle_center);
        if(sel) {
            canvas.fillRoundRect(7, cy - 6, 14, 13, 3, canvas.color565(255, 190, 90));
            canvas.setTextColor(BLACK);
        } else {
            canvas.drawRoundRect(7, cy - 6, 14, 13, 3, canvas.color565(60, 80, 100));
            canvas.setTextColor(canvas.color565(130, 150, 170));
        }
        canvas.drawString(num, 14, cy + 1);

        /* used this session: small green dot on the badge */
        if(counts[i] > 0) canvas.fillCircle(20, cy - 5, 2, GREEN);

        /* name: clipped to its column, selected one scrolls if too long */
        canvas.setFont(&fonts::FreeSansBold9pt7b);
        canvas.setTextDatum(middle_left);
        canvas.setTextColor(sel ? WHITE : canvas.color565(150, 175, 200));
        int w = canvas.textWidth(BEACONS[i].name);
        int off = sel ? marqueeOffset(w - nameW, t - selSinceMs) : 0;
        canvas.setClipRect(nameX, y, nameW, ROW_H);
        canvas.drawString(BEACONS[i].name, nameX - off, cy + 1);
        canvas.clearClipRect();

        /* fade hint on unselected names that are cut off */
        if(!sel && w > nameW) {
            canvas.setFont(&fonts::Font0);
            canvas.setTextDatum(middle_right);
            canvas.fillRect(nameX + nameW - 12, y + 2, 12, ROW_H - 4, BLACK);
            canvas.setTextColor(canvas.color565(110, 130, 150));
            canvas.drawString("..", nameX + nameW, cy + 1);
        }
    }

    /* ---- scrollbar ---- */
    if(BEACON_COUNT > (size_t)VISIBLE_ROWS) {
        int trackY = HEADER_H + 2, trackH = VISIBLE_ROWS * ROW_H - 4;
        int thumbH = trackH * VISIBLE_ROWS / BEACON_COUNT;
        if(thumbH < 8) thumbH = 8;
        int thumbY = trackY + (trackH - thumbH) * menuTop / (BEACON_COUNT - VISIBLE_ROWS);
        canvas.fillRoundRect(234, trackY, 3, trackH, 1, canvas.color565(25, 35, 50));
        canvas.fillRoundRect(234, thumbY, 3, thumbH, 1, canvas.color565(0, 200, 255));
    }

    /* ---- footer ---- */
    int fy = drawFooterBar();
    int x = 5;
    x = drawKeyHint(x, fy, ";.", "move");
    x = drawKeyHint(x, fy, "ok", "go");
    drawKeyHint(x, fy, "opt", "options");
}

/* Satellite dish aimed up-right. (cx, cy) is the centre of the bowl's
 * curvature; waves radiate from the feed horn only while broadcasting. */
static void drawDish(int cx, int cy, bool on, uint32_t t) {
    const float DEG = 0.01745329f;
    const int R = 15;          /* bowl radius */
    const float AIM = -45.0f;  /* direction the dish faces (screen degrees) */
    const float BACK = AIM + 180.0f;

    uint16_t body = on ? canvas.color565(180, 195, 210) : canvas.color565(80, 88, 96);
    uint16_t shade = on ? canvas.color565(90, 105, 120) : canvas.color565(45, 50, 56);

    /* points on the dish */
    int rimAx = cx + (int)(R * cosf((BACK - 60) * DEG)), rimAy = cy + (int)(R * sinf((BACK - 60) * DEG));
    int rimBx = cx + (int)(R * cosf((BACK + 60) * DEG)), rimBy = cy + (int)(R * sinf((BACK + 60) * DEG));
    int backX = cx + (int)(R * cosf(BACK * DEG)), backY = cy + (int)(R * sinf(BACK * DEG));
    int feedX = cx + (int)(4 * cosf(AIM * DEG)), feedY = cy + (int)(4 * sinf(AIM * DEG));

    /* stand */
    int footY = backY + 9;
    canvas.fillTriangle(backX, backY, backX - 7, footY, backX + 7, footY, shade);
    canvas.fillRect(backX - 10, footY, 21, 3, body);

    /* bowl: filled face, then a thick shell along the back */
    canvas.fillTriangle(rimAx, rimAy, rimBx, rimBy, backX, backY, shade);
    canvas.fillArc(cx, cy, R, R - 3, BACK - 60, BACK + 60, body);
    canvas.drawLine(rimAx, rimAy, rimBx, rimBy, body);

    /* feed struts + horn */
    canvas.drawLine(rimAx, rimAy, feedX, feedY, body);
    canvas.drawLine(rimBx, rimBy, feedX, feedY, body);
    canvas.drawLine(backX, backY, feedX, feedY, body);

    if(!on) {
        canvas.fillCircle(feedX, feedY, 2, canvas.color565(60, 60, 60));
        return;
    }

    int pulse = triangle64(t / 15);
    canvas.fillCircle(feedX, feedY, 3, dim(0, 255, 80, 140 + pulse * 3));

    /* radiating waves */
    const int WAVES = 3, RMIN = 6, RMAX = 30, span = RMAX - RMIN;
    for(int k = 0; k < WAVES; k++) {
        int r = RMIN + (int)((t / 30 + k * span / WAVES) % span);
        int level = 255 - (r - RMIN) * 220 / span;
        canvas.drawArc(feedX, feedY, r, r - 2, AIM + 360 - 35, AIM + 360 + 35, dim(0, 255, 80, level));
    }
}

static void drawBroadcast() {
    const BeaconEntry& e = BEACONS[selected];

    uint32_t t = millis();
    canvas.fillScreen(BLACK);

    char pos[12];
    snprintf(pos, sizeof(pos), "%u/%u", (unsigned)(selected + 1), (unsigned)BEACON_COUNT);
    drawHeader(e.name, pos, t);

    canvas.setFont(&fonts::Font0);
    canvas.setTextDatum(top_left);

    canvas.setTextSize(3);
    canvas.setTextColor(broadcasting ? GREEN : LIGHTGREY);
    canvas.drawString(broadcasting ? "BROADCASTING" : "Stopped", 6, 40);

    char buf[32];
    canvas.setTextSize(2);
    canvas.setTextColor(WHITE);
    snprintf(buf, sizeof(buf), "Broadcasts: %lu", (unsigned long)counts[selected]);
    canvas.drawString(buf, 6, 78);

    drawDish(198, 96, broadcasting, millis()); /* raised so the stand clears the footer */

    /* ---- footer (same style as the menu) ---- */
    int fy = drawFooterBar();
    int x = drawKeyHint(5, fy, "ok", broadcasting ? "stop" : "start");
    x = drawKeyHint(x, fy, "del", "back");
    drawKeyHint(x, fy, "opt", "options");
}

/* Square on/off switch, right edge at `right`, centred on `cy`. */
static void drawToggle(int right, int cy, bool on) {
    const int w = 34, h = 13;
    int x = right - w, y = cy - h / 2;
    canvas.setFont(&fonts::Font0);
    canvas.setTextDatum(middle_center);
    if(on) {
        canvas.fillRect(x, y, w, h, canvas.color565(80, 220, 120));
        canvas.setTextColor(BLACK);
        canvas.drawString("ON", x + w / 2, cy + 1);
    } else {
        canvas.drawRect(x, y, w, h, canvas.color565(110, 130, 150));
        canvas.setTextColor(canvas.color565(110, 130, 150));
        canvas.drawString("OFF", x + w / 2, cy + 1);
    }
}

/* 0..VOLUME_LEVELS segmented bar with its value, right edge at `right`. */
static void drawLevelBar(int right, int cy, int level, bool sel) {
    const int segW = 5, gap = 2;
    int barW = VOLUME_LEVELS * (segW + gap) - gap;
    int bx = right - barW;
    for(int i = 0; i < VOLUME_LEVELS; i++) {
        int sx = bx + i * (segW + gap);
        if(i < level)
            canvas.fillRect(sx, cy - 5, segW, 11, canvas.color565(0, 200, 255));
        else
            canvas.drawRect(sx, cy - 5, segW, 11, canvas.color565(40, 60, 80));
    }

    canvas.setFont(&fonts::Font0);
    canvas.setTextDatum(middle_right);
    canvas.setTextColor(sel ? WHITE : canvas.color565(150, 175, 200));
    char txt[6];
    if(level == 0)
        snprintf(txt, sizeof(txt), "MUTE");
    else
        snprintf(txt, sizeof(txt), "%d", level);
    canvas.drawString(txt, bx - 6, cy + 1);
}

static void drawOptions() {
    uint32_t t = millis();
    canvas.fillScreen(BLACK);
    drawStarfield(t);
    drawHeader("OPTIONS", "v" APP_VERSION, t);

    for(size_t i = 0; i < OPTION_COUNT; i++) {
        int y = HEADER_H + (int)i * ROW_H;
        int cy = y + ROW_H / 2;
        bool sel = (i == optSelected);

        if(sel) canvas.fillRect(2, y + 1, 236, ROW_H - 2, canvas.color565(0, 55, 85));

        canvas.setFont(&fonts::FreeSansBold9pt7b);
        canvas.setTextDatum(middle_left);
        canvas.setTextColor(sel ? WHITE : canvas.color565(150, 175, 200));
        canvas.drawString(OPTIONS[i].label, 10, cy + 1);

        if(OPTIONS[i].toggle)
            drawToggle(232, cy, *OPTIONS[i].toggle);
        else
            drawLevelBar(232, cy, *OPTIONS[i].level, sel);
    }

    /* help text for the highlighted option */
    canvas.setFont(&fonts::Font0);
    canvas.setTextDatum(top_left);
    canvas.setTextColor(canvas.color565(110, 130, 150));
    canvas.drawString(OPTIONS[optSelected].help, 10, HEADER_H + (int)OPTION_COUNT * ROW_H + 6);

    int fy = drawFooterBar();
    int x = OPTIONS[optSelected].toggle ? drawKeyHint(5, fy, "ok", "toggle")
                                        : drawKeyHint(5, fy, ",/", "adjust");
    if(OPTION_COUNT > 1) x = drawKeyHint(x, fy, ";.", "move");
    drawKeyHint(x, fy, "opt", "close");
}

static void openOptions() {
    optionsReturn = screen;
    goTo(SCREEN_OPTIONS);
}

static void toggleOption(OptionItem& o) {
    if(!o.toggle) return;
    *o.toggle = !*o.toggle;
    saveSetting(o);
    /* apply immediately if a beacon is live */
    if(o.toggle == &soundEnabled && broadcasting) {
        if(soundEnabled)
            soundStart();
        else
            soundStop();
    }
}

/* ---------- volume ---------- */
static void changeVolume(int delta) {
    int v = stepVolume(volumeLevel, delta);
    volumeShownMs = millis();
    volumePopup = (screen != SCREEN_OPTIONS); /* options shows its own bar */
    if(v == volumeLevel) return; /* already at min/max: just show the popup */
    volumeLevel = v;
    M5.Speaker.setVolume(speakerVolume(volumeLevel));

    prefs.begin("beacon", false);
    prefs.putUChar("volume", (uint8_t)volumeLevel);
    prefs.end();

    /* short click so the new level can be heard when nothing is playing */
    if(!broadcasting && soundEnabled && volumeLevel > 0) M5.Speaker.tone(1800, 30);
}

/* Small speaker icon; crossed out when muted. */
static void drawSpeakerIcon(int x, int cy, bool muted, uint16_t c) {
    canvas.fillRect(x, cy - 3, 4, 7, c);
    canvas.fillTriangle(x + 3, cy, x + 9, cy - 6, x + 9, cy + 6, c);
    if(muted) {
        uint16_t red = canvas.color565(255, 70, 50);
        canvas.drawLine(x + 12, cy - 4, x + 19, cy + 3, red);
        canvas.drawLine(x + 12, cy + 3, x + 19, cy - 4, red);
    } else {
        canvas.drawArc(x + 9, cy, 5, 4, 315, 360, c);
        canvas.drawArc(x + 9, cy, 5, 4, 0, 45, c);
        canvas.drawArc(x + 9, cy, 9, 8, 315, 360, c);
        canvas.drawArc(x + 9, cy, 9, 8, 0, 45, c);
    }
}

/* Volume popup drawn over whatever screen is showing, for a moment after +/-. */
static void drawVolumePopup() {
    if(!volumePopup) return;
    if(millis() - volumeShownMs >= VOLUME_POPUP_MS || screen == SCREEN_SPLASH || screen == SCREEN_WARP) {
        volumePopup = false;
        return;
    }

    const int w = 150, h = 30, x = (240 - w) / 2, y = 45;
    canvas.fillRect(x, y, w, h, canvas.color565(8, 14, 22));
    canvas.drawRect(x, y, w, h, canvas.color565(0, 200, 255));

    uint16_t fg = canvas.color565(200, 235, 255);
    int cy = y + h / 2;
    drawSpeakerIcon(x + 8, cy, volumeLevel == 0, fg);

    /* segmented bar */
    const int segW = 7, gap = 2, bx = x + 32;
    for(int i = 0; i < VOLUME_LEVELS; i++) {
        int sx = bx + i * (segW + gap);
        if(i < volumeLevel)
            canvas.fillRect(sx, cy - 5, segW, 11, canvas.color565(0, 200, 255));
        else
            canvas.drawRect(sx, cy - 5, segW, 11, canvas.color565(40, 60, 80));
    }

    canvas.setFont(&fonts::Font0);
    canvas.setTextSize(1);
    canvas.setTextDatum(middle_right);
    canvas.setTextColor(fg);
    char txt[6];
    if(volumeLevel == 0)
        snprintf(txt, sizeof(txt), "MUTE");
    else
        snprintf(txt, sizeof(txt), "%d", volumeLevel);
    canvas.drawString(txt, x + w - 6, cy + 1);
}

/* ---------- light-speed transition ---------- */
static float randUnit() { return (float)(esp_random() & 0xFFFF) / 65535.0f; }

static void spawnWarpStar(WarpStar& s, bool anyDepth) {
    s.x = randUnit() * 2.0f - 1.0f;
    s.y = (randUnit() * 2.0f - 1.0f) * 0.6f; /* screen is wider than tall */
    s.z = anyDepth ? 0.15f + randUnit() * 0.85f : 1.0f;
}

static void startWarp() {
    for(auto& s : warpStars) spawnWarpStar(s, true);
    warpLastMs = millis();
    goTo(SCREEN_WARP);
}

/* Blend the whole canvas toward white; level 0 = untouched, 255 = white.
 * Sprite pixels are byte-swapped RGB565. */
static void whiteOverlay(int level) {
    if(level <= 0) return;
    uint16_t* px = (uint16_t*)canvas.getBuffer();
    if(!px) return;
    size_t n = (size_t)canvas.width() * canvas.height();
    for(size_t i = 0; i < n; i++) {
        px[i] = __builtin_bswap16(blendToWhite565(__builtin_bswap16(px[i]), level));
    }
}

static void drawWarp() {
    uint32_t now = millis();
    uint32_t t = now - screenEnteredMs;
    float dt = (now - warpLastMs) / 1000.0f;
    warpLastMs = now;

    /* finished jumping: reveal the menu out of the white flash */
    if(t >= WARP_MS) {
        drawMenu();
        uint32_t r = t - WARP_MS;
        whiteOverlay(255 - (int)(r * 255 / WARP_REVEAL_MS));
        return;
    }

    /* speed ramps up quadratically: gentle drift -> full streak */
    float p = (float)t / WARP_MS;
    float speed = 0.15f + 3.5f * p * p;      /* depth units per second */
    float trail = 0.02f + 0.30f * p;         /* streak length in depth units */
    const float cx = 120.0f, cy = 67.0f, focal = 60.0f;

    canvas.fillScreen(BLACK);
    for(auto& s : warpStars) {
        s.z -= speed * dt;
        if(s.z <= 0.02f) spawnWarpStar(s, false);

        float zTail = s.z + trail;
        int x0 = (int)(cx + s.x / s.z * focal);
        int y0 = (int)(cy + s.y / s.z * focal);
        int x1 = (int)(cx + s.x / zTail * focal);
        int y1 = (int)(cy + s.y / zTail * focal);

        /* nearer stars are brighter and whiter, far ones blue-ish */
        int level = (int)((1.0f - s.z) * 255.0f) + 40;
        uint16_t c = dim(170 + (int)(85 * p), 210 + (int)(45 * p), 255, level);
        canvas.drawLine(x1, y1, x0, y0, c);
        if(s.z < 0.35f) canvas.drawLine(x1 + 1, y1, x0 + 1, y0, c); /* thicken close streaks */
    }

    /* final stretch: everything washes out to white */
    if(t > WARP_MS - WARP_FLASH_MS) {
        whiteOverlay((int)((t - (WARP_MS - WARP_FLASH_MS)) * 255 / WARP_FLASH_MS));
    }
}

/* ---------- arduino ---------- */
void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    /* M5GFX >= 0.3.0 bakes a rotation offset into the Cardputer panel, so
     * rotation 0 is already upright landscape on the ADV. The setRotation(1)
     * that older M5GFX releases needed now turns the screen sideways. */
    M5Cardputer.Display.setRotation(0);
    M5Cardputer.Display.setBrightness(120);
    loadSettings();
    M5.Speaker.setVolume(speakerVolume(volumeLevel));

    canvas.createSprite(M5Cardputer.Display.width(), M5Cardputer.Display.height());

    NimBLEDevice::init("");
    NimBLEDevice::setPower(ESP_PWR_LVL_P3);

    goTo(SCREEN_SPLASH);
}

void loop() {
    M5Cardputer.update();
    Keys k = readKeys();

    switch(screen) {
    case SCREEN_SPLASH:
        if(k.any) startWarp(); /* stay until a key is pressed */
        else drawSplash();
        if(screen == SCREEN_WARP) drawWarp();
        break;

    case SCREEN_WARP:
        /* keys are ignored until the jump finishes */
        if(millis() - screenEnteredMs >= WARP_MS + WARP_REVEAL_MS) {
            goTo(SCREEN_MENU);
            drawMenu();
        } else {
            drawWarp();
        }
        break;

    case SCREEN_MENU:
        if(k.opt) {
            openOptions();
            drawOptions();
            break;
        }
        if(k.up && selected > 0) selected--;
        if(k.down && selected + 1 < BEACON_COUNT) selected++;
        if(k.digit >= 0 && (size_t)k.digit < BEACON_COUNT) openBeacon(k.digit);
        else if(k.enter) openBeacon(selected);
        keepSelectionVisible();
        drawMenu();
        break;

    case SCREEN_BROADCAST:
        if(k.opt) {
            openOptions(); /* beacon keeps running underneath */
            drawOptions();
            break;
        }
        if(k.enter) {
            if(broadcasting) {
                beaconStop();
                broadcasting = false;
            } else {
                broadcasting = beaconStart(BEACONS[selected]);
                if(broadcasting) counts[selected]++;
            }
        } else if(k.back) {
            beaconStop(); /* never leave a beacon running in the background */
            broadcasting = false;
            goTo(SCREEN_MENU);
        }
        drawBroadcast();
        break;

    case SCREEN_OPTIONS:
        if(k.up && optSelected > 0) optSelected--;
        if(k.down && optSelected + 1 < OPTION_COUNT) optSelected++;
        if(k.enter || k.space) toggleOption(OPTIONS[optSelected]);
        if(OPTIONS[optSelected].level) {
            if(k.right) changeVolume(+1);
            if(k.left) changeVolume(-1);
        }
        if(k.opt || k.back) {
            goTo(optionsReturn);
            if(screen == SCREEN_MENU) drawMenu();
            else drawBroadcast();
            break;
        }
        drawOptions();
        break;
    }

    /* volume keys work everywhere past the splash */
    if(screen != SCREEN_SPLASH && screen != SCREEN_WARP) {
        if(k.volUp) changeVolume(+1);
        if(k.volDown) changeVolume(-1);
    }
    drawVolumePopup();

    canvas.pushSprite(0, 0);
    delay(16);
}
