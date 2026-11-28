#pragma once

/*
 * Desktop-simulator stand-in for NimBLE-Arduino. Nothing is transmitted;
 * advertising start/stop is printed to the terminal so the payload for the
 * selected beacon can be checked.
 */

#include <cstdint>
#include <cstdio>
#include <string>

#define BLE_GAP_CONN_MODE_NON 0
#define ESP_PWR_LVL_P3 0

class NimBLEAdvertisementData {
public:
    void addData(const std::string& d) { payload += d; }
    std::string payload;
};

class NimBLEAdvertising {
public:
    void setAdvertisementData(const NimBLEAdvertisementData& d) { _data = d; }
    void setScanResponse(bool) {}
    void setAdvertisementType(uint8_t) {}
    void setMinInterval(uint16_t v) { _min = v; }
    void setMaxInterval(uint16_t v) { _max = v; }

    bool start() {
        std::printf("[BLE] advertising start (%.1f-%.1f ms):", _min * 0.625, _max * 0.625);
        for(unsigned char c : _data.payload) std::printf(" %02X", c);
        std::printf("\n");
        std::fflush(stdout);
        _on = true;
        return true;
    }

    void stop() {
        if(_on) {
            std::printf("[BLE] advertising stop\n");
            std::fflush(stdout);
        }
        _on = false;
    }

    bool isAdvertising() const { return _on; }

private:
    NimBLEAdvertisementData _data;
    uint16_t _min = 0, _max = 0;
    bool _on = false;
};

class NimBLEDevice {
public:
    static void init(const std::string&) {}
    static void setPower(int) {}
    static NimBLEAdvertising* getAdvertising() {
        static NimBLEAdvertising adv;
        return &adv;
    }
};
