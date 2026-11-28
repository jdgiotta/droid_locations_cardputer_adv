#pragma once

/*
 * Desktop-simulator stand-in for the ESP32 Arduino Preferences (NVS) API.
 * Values live in memory for the run, so settings reset when the window closes.
 */

#include <cstdint>
#include <map>
#include <string>

class Preferences {
public:
    bool begin(const char* ns, bool /*readOnly*/ = false) {
        _ns = ns;
        return true;
    }
    void end() {}

    bool getBool(const char* key, bool def = false) {
        auto it = store().find(_ns + "/" + key);
        return it == store().end() ? def : it->second;
    }
    size_t putBool(const char* key, bool value) {
        store()[_ns + "/" + key] = value;
        return 1;
    }

    uint8_t getUChar(const char* key, uint8_t def = 0) {
        auto it = bytes().find(_ns + "/" + key);
        return it == bytes().end() ? def : it->second;
    }
    size_t putUChar(const char* key, uint8_t value) {
        bytes()[_ns + "/" + key] = value;
        return 1;
    }

private:
    static std::map<std::string, uint8_t>& bytes() {
        static std::map<std::string, uint8_t> s;
        return s;
    }
    static std::map<std::string, bool>& store() {
        static std::map<std::string, bool> s;
        return s;
    }
    std::string _ns;
};
