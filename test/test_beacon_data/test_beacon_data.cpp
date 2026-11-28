#include <unity.h>

#include <cstring>
#include <set>
#include <string>

#include "beacon_data.h"

void setUp() {}
void tearDown() {}

/* Table must be non-empty and the menu's 1-9 hotkeys must point at entries. */
static void test_table_not_empty() { TEST_ASSERT_TRUE(BEACON_COUNT > 0); }

static void test_names_present_and_unique() {
    std::set<std::string> seen;
    for(size_t i = 0; i < BEACON_COUNT; i++) {
        TEST_ASSERT_NOT_NULL_MESSAGE(BEACONS[i].name, "name is null");
        TEST_ASSERT_TRUE_MESSAGE(std::strlen(BEACONS[i].name) > 0, "name is empty");
        TEST_ASSERT_TRUE_MESSAGE(seen.insert(BEACONS[i].name).second, BEACONS[i].name);
    }
}

/* BLE legacy advertising payloads are at most 31 bytes. */
static void test_length_fits_legacy_advertising() {
    for(size_t i = 0; i < BEACON_COUNT; i++) {
        TEST_ASSERT_TRUE_MESSAGE(BEACONS[i].len >= 3, BEACONS[i].name);
        TEST_ASSERT_TRUE_MESSAGE(BEACONS[i].len <= 31, BEACONS[i].name);
    }
}

/* The AD structures (length, type, data...) must tile `len` exactly. */
static void test_ad_structures_parse_exactly() {
    for(size_t i = 0; i < BEACON_COUNT; i++) {
        const BeaconEntry& e = BEACONS[i];
        size_t pos = 0;
        while(pos < e.len) {
            uint8_t adLen = e.adv[pos];
            TEST_ASSERT_TRUE_MESSAGE(adLen > 0, e.name);
            pos += 1 + adLen;
        }
        TEST_ASSERT_EQUAL_UINT_MESSAGE(e.len, pos, e.name);
    }
}

/* main.cpp hands the raw bytes to NimBLE, so the Flags AD must be included. */
static void test_starts_with_flags_ad() {
    for(size_t i = 0; i < BEACON_COUNT; i++) {
        const uint8_t* a = BEACONS[i].adv;
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x02, a[0], BEACONS[i].name);
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x01, a[1], BEACONS[i].name);
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x06, a[2], BEACONS[i].name);
    }
}

/* Galaxy's Edge location beacon: manufacturer data, company 0x0183 (LE),
 * beacon type 0x0A with a 4-byte body. */
static void test_manufacturer_data_is_galaxys_edge_location_beacon() {
    for(size_t i = 0; i < BEACON_COUNT; i++) {
        const uint8_t* a = BEACONS[i].adv;
        const char* n = BEACONS[i].name;
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x09, a[3], n); /* AD length */
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xFF, a[4], n); /* manufacturer specific */
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x83, a[5], n); /* company id 0x0183 LE */
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x01, a[6], n);
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x0A, a[7], n); /* location beacon */
        TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x04, a[8], n);
    }
}

/* Two entries with the same bytes would be indistinguishable to a droid. */
static void test_payloads_unique() {
    for(size_t i = 0; i < BEACON_COUNT; i++) {
        for(size_t j = i + 1; j < BEACON_COUNT; j++) {
            bool same = BEACONS[i].len == BEACONS[j].len &&
                        std::memcmp(BEACONS[i].adv, BEACONS[j].adv, BEACONS[i].len) == 0;
            TEST_ASSERT_FALSE_MESSAGE(same, BEACONS[j].name);
        }
    }
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_table_not_empty);
    RUN_TEST(test_names_present_and_unique);
    RUN_TEST(test_length_fits_legacy_advertising);
    RUN_TEST(test_ad_structures_parse_exactly);
    RUN_TEST(test_starts_with_flags_ad);
    RUN_TEST(test_manufacturer_data_is_galaxys_edge_location_beacon);
    RUN_TEST(test_payloads_unique);
    return UNITY_END();
}
