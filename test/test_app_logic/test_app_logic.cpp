#include <unity.h>

#include <string>
#include <vector>

#include "app_logic.h"

void setUp() {}
void tearDown() {}

static Keys keys(const std::string& word, bool enter = false, bool del = false, bool opt = false) {
    return decodeKeys(std::vector<char>(word.begin(), word.end()), enter, del, opt);
}

/* ---------- decodeKeys ---------- */
static void test_keys_up_down() {
    Keys k = keys(";");
    TEST_ASSERT_TRUE(k.any);
    TEST_ASSERT_TRUE(k.up);
    TEST_ASSERT_FALSE(k.down);

    k = keys(".");
    TEST_ASSERT_TRUE(k.down);
    TEST_ASSERT_FALSE(k.up);
}

static void test_keys_enter_and_back() {
    TEST_ASSERT_TRUE(keys("", true, false).enter);
    TEST_ASSERT_TRUE(keys("", false, true).back); /* backspace */
    TEST_ASSERT_TRUE(keys("`").back);             /* esc */
    TEST_ASSERT_FALSE(keys("a").back);
}

static void test_keys_digits_are_zero_based() {
    TEST_ASSERT_EQUAL_INT(0, keys("1").digit);
    TEST_ASSERT_EQUAL_INT(8, keys("9").digit);
    TEST_ASSERT_EQUAL_INT(-1, keys("0").digit); /* 0 is not a hotkey */
    TEST_ASSERT_EQUAL_INT(-1, keys("x").digit);
}

static void test_keys_other_key_still_counts_as_any() {
    Keys k = keys("q");
    TEST_ASSERT_TRUE(k.any); /* splash advances on any key */
    TEST_ASSERT_FALSE(k.up || k.down || k.enter || k.back);
}

static void test_keys_opt_and_space() {
    TEST_ASSERT_TRUE(keys("", false, false, true).opt);
    TEST_ASSERT_FALSE(keys(";").opt);
    TEST_ASSERT_TRUE(keys(" ").space);
    TEST_ASSERT_FALSE(keys(" ").enter);
}

static void test_keys_left_right() {
    TEST_ASSERT_TRUE(keys(",").left);
    TEST_ASSERT_TRUE(keys("/").right);
    TEST_ASSERT_FALSE(keys(",").right);
    TEST_ASSERT_FALSE(keys(";").left);
}

static void test_keys_volume() {
    TEST_ASSERT_TRUE(keys("=").volUp);
    TEST_ASSERT_TRUE(keys("+").volUp); /* shift held */
    TEST_ASSERT_TRUE(keys("-").volDown);
    TEST_ASSERT_TRUE(keys("_").volDown); /* shift held */
    TEST_ASSERT_FALSE(keys("-").volUp);
    TEST_ASSERT_FALSE(keys("=").volDown);
}

/* ---------- volume ---------- */
static void test_step_volume_clamps() {
    TEST_ASSERT_EQUAL_INT(7, stepVolume(6, +1));
    TEST_ASSERT_EQUAL_INT(5, stepVolume(6, -1));
    TEST_ASSERT_EQUAL_INT(0, stepVolume(0, -1));
    TEST_ASSERT_EQUAL_INT(VOLUME_LEVELS, stepVolume(VOLUME_LEVELS, +1));
    TEST_ASSERT_EQUAL_INT(VOLUME_LEVELS, stepVolume(200, 0)); /* bad saved value */
}

static void test_speaker_volume_mapping() {
    TEST_ASSERT_EQUAL_UINT8(0, speakerVolume(0));
    TEST_ASSERT_EQUAL_UINT8(255, speakerVolume(VOLUME_LEVELS));
    TEST_ASSERT_EQUAL_UINT8(127, speakerVolume(5));
    int prev = -1;
    for(int l = 0; l <= VOLUME_LEVELS; l++) {
        TEST_ASSERT_TRUE(speakerVolume(l) > prev);
        prev = speakerVolume(l);
    }
}

/* ---------- scrollTopFor ---------- */
static void test_scroll_stays_when_visible() {
    TEST_ASSERT_EQUAL_UINT(0, scrollTopFor(0, 0, 5));
    TEST_ASSERT_EQUAL_UINT(0, scrollTopFor(4, 0, 5));
    TEST_ASSERT_EQUAL_UINT(3, scrollTopFor(5, 3, 5));
}

static void test_scroll_down_past_bottom() {
    TEST_ASSERT_EQUAL_UINT(1, scrollTopFor(5, 0, 5));  /* one row past */
    TEST_ASSERT_EQUAL_UINT(5, scrollTopFor(9, 0, 5));  /* jump (digit key) */
}

static void test_scroll_up_past_top() {
    TEST_ASSERT_EQUAL_UINT(2, scrollTopFor(2, 3, 5));
    TEST_ASSERT_EQUAL_UINT(0, scrollTopFor(0, 7, 5));
}

/* ---------- marqueeOffset ---------- */
static void test_marquee_no_overflow_never_moves() {
    TEST_ASSERT_EQUAL_INT(0, marqueeOffset(0, 0));
    TEST_ASSERT_EQUAL_INT(0, marqueeOffset(-10, 5000));
}

static void test_marquee_pauses_scrolls_and_holds() {
    const int overflow = 20;
    TEST_ASSERT_EQUAL_INT(0, marqueeOffset(overflow, 0));          /* start pause */
    TEST_ASSERT_EQUAL_INT(0, marqueeOffset(overflow, 40 * 30));    /* end of pause */
    TEST_ASSERT_EQUAL_INT(10, marqueeOffset(overflow, 50 * 30));   /* mid scroll */
    TEST_ASSERT_EQUAL_INT(20, marqueeOffset(overflow, 60 * 30));   /* fully scrolled */
    TEST_ASSERT_EQUAL_INT(20, marqueeOffset(overflow, 99 * 30));   /* end pause */
    TEST_ASSERT_EQUAL_INT(0, marqueeOffset(overflow, 100 * 30));   /* cycle repeats */
}

static void test_marquee_always_in_range() {
    for(uint32_t ms = 0; ms < 20000; ms += 7) {
        int off = marqueeOffset(33, ms);
        TEST_ASSERT_TRUE(off >= 0 && off <= 33);
    }
}

/* ---------- colour / animation ---------- */
static void test_scale_channel() {
    TEST_ASSERT_EQUAL_UINT8(0, scaleChannel(200, 0));
    TEST_ASSERT_EQUAL_UINT8(200, scaleChannel(200, 255));
    TEST_ASSERT_EQUAL_UINT8(100, scaleChannel(200, 128)); /* 200*128/255 = 100 */
    TEST_ASSERT_EQUAL_UINT8(0, scaleChannel(200, -50));   /* clamped */
    TEST_ASSERT_EQUAL_UINT8(200, scaleChannel(200, 999)); /* clamped */
}

static void test_triangle_wave() {
    TEST_ASSERT_EQUAL_INT(0, triangle64(0));
    TEST_ASSERT_EQUAL_INT(31, triangle64(31));
    TEST_ASSERT_EQUAL_INT(31, triangle64(32));
    TEST_ASSERT_EQUAL_INT(0, triangle64(63));
    TEST_ASSERT_EQUAL_INT(0, triangle64(64)); /* wraps */
    for(uint32_t i = 0; i < 200; i++) {
        int v = triangle64(i);
        TEST_ASSERT_TRUE(v >= 0 && v <= 31);
    }
}

static void test_blend_to_white_endpoints() {
    TEST_ASSERT_EQUAL_HEX16(0x0000, blendToWhite565(0x0000, 0));
    TEST_ASSERT_EQUAL_HEX16(0x1234, blendToWhite565(0x1234, 0));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, blendToWhite565(0x0000, 255));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, blendToWhite565(0xF800, 255));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, blendToWhite565(0x1234, 999)); /* clamped */
}

static void test_blend_to_white_midway_and_monotonic() {
    uint16_t half = blendToWhite565(0x0000, 128); /* black halfway -> mid grey */
    TEST_ASSERT_EQUAL_INT(15, half >> 11);
    TEST_ASSERT_EQUAL_INT(31, (half >> 5) & 0x3F);
    TEST_ASSERT_EQUAL_INT(15, half & 0x1F);

    int prev = -1;
    for(int level = 0; level <= 255; level++) {
        int g = (blendToWhite565(0x0000, level) >> 5) & 0x3F;
        TEST_ASSERT_TRUE(g >= prev); /* never gets darker as level rises */
        prev = g;
    }
}

/* ---------- battery ---------- */
static void test_battery_fill() {
    TEST_ASSERT_EQUAL_INT(0, batteryFillPx(-1, 10));  /* unknown */
    TEST_ASSERT_EQUAL_INT(0, batteryFillPx(0, 10));
    TEST_ASSERT_EQUAL_INT(1, batteryFillPx(3, 10));   /* any charge is visible */
    TEST_ASSERT_EQUAL_INT(5, batteryFillPx(50, 10));
    TEST_ASSERT_EQUAL_INT(10, batteryFillPx(100, 10));
    TEST_ASSERT_EQUAL_INT(10, batteryFillPx(150, 10)); /* clamped */
}

static void test_battery_tier() {
    TEST_ASSERT_EQUAL_INT(BATTERY_UNKNOWN, batteryTier(-1));
    TEST_ASSERT_EQUAL_INT(BATTERY_LOW, batteryTier(0));
    TEST_ASSERT_EQUAL_INT(BATTERY_LOW, batteryTier(19));
    TEST_ASSERT_EQUAL_INT(BATTERY_MID, batteryTier(20));
    TEST_ASSERT_EQUAL_INT(BATTERY_MID, batteryTier(49));
    TEST_ASSERT_EQUAL_INT(BATTERY_OK, batteryTier(50));
    TEST_ASSERT_EQUAL_INT(BATTERY_OK, batteryTier(100));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_keys_up_down);
    RUN_TEST(test_keys_enter_and_back);
    RUN_TEST(test_keys_digits_are_zero_based);
    RUN_TEST(test_keys_other_key_still_counts_as_any);
    RUN_TEST(test_keys_opt_and_space);
    RUN_TEST(test_keys_left_right);
    RUN_TEST(test_keys_volume);
    RUN_TEST(test_step_volume_clamps);
    RUN_TEST(test_speaker_volume_mapping);
    RUN_TEST(test_scroll_stays_when_visible);
    RUN_TEST(test_scroll_down_past_bottom);
    RUN_TEST(test_scroll_up_past_top);
    RUN_TEST(test_marquee_no_overflow_never_moves);
    RUN_TEST(test_marquee_pauses_scrolls_and_holds);
    RUN_TEST(test_marquee_always_in_range);
    RUN_TEST(test_scale_channel);
    RUN_TEST(test_triangle_wave);
    RUN_TEST(test_blend_to_white_endpoints);
    RUN_TEST(test_blend_to_white_midway_and_monotonic);
    RUN_TEST(test_battery_fill);
    RUN_TEST(test_battery_tier);
    return UNITY_END();
}
