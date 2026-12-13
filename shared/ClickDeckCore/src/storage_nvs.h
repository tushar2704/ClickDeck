#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifndef CLICKDECK_NATIVE_TEST
#include <Preferences.h>
#else
#include <map>
#include <string>
#include <vector>
#endif

namespace clickdeck {

// Clean-room NVS storage wrapper supporting ESP32 Preferences and native unit-test mocks.
class NvsStore {
public:
    bool begin(const char* ns, bool readOnly = false) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.begin(ns, readOnly);
#else
        ns_ = ns ? ns : "";
        readOnly_ = readOnly;
        return !ns_.empty();
#endif
    }

    void end() {
#ifndef CLICKDECK_NATIVE_TEST
        prefs_.end();
#endif
    }

    uint8_t getU8(const char* key, uint8_t def = 0) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.getUChar(key, def);
#else
        auto it = u32Map().find(fullKey(key));
        return it == u32Map().end() ? def : static_cast<uint8_t>(it->second);
#endif
    }

    bool putU8(const char* key, uint8_t val) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.putUChar(key, val) > 0;
#else
        if (readOnly_) return false;
        u32Map()[fullKey(key)] = val;
        return true;
#endif
    }

    uint32_t getU32(const char* key, uint32_t def = 0) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.getUInt(key, def);
#else
        auto it = u32Map().find(fullKey(key));
        return it == u32Map().end() ? def : it->second;
#endif
    }

    bool putU32(const char* key, uint32_t val) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.putUInt(key, val) > 0;
#else
        if (readOnly_) return false;
        u32Map()[fullKey(key)] = val;
        return true;
#endif
    }

    int32_t getI32(const char* key, int32_t def = 0) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.getInt(key, def);
#else
        auto it = u32Map().find(fullKey(key));
        return it == u32Map().end() ? def : static_cast<int32_t>(it->second);
#endif
    }

    bool putI32(const char* key, int32_t val) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.putInt(key, val) > 0;
#else
        if (readOnly_) return false;
        u32Map()[fullKey(key)] = static_cast<uint32_t>(val);
        return true;
#endif
    }

    bool getStr(const char* key, char* out, size_t maxLen, const char* def = "") {
        if (!out || maxLen == 0) return false;
#ifndef CLICKDECK_NATIVE_TEST
        String s = prefs_.getString(key, def ? def : "");
        strncpy(out, s.c_str(), maxLen - 1);
        out[maxLen - 1] = '\0';
        return prefs_.isKey(key);
#else
        auto it = strMap().find(fullKey(key));
        const char* src = (it != strMap().end()) ? it->second.c_str() : (def ? def : "");
        strncpy(out, src, maxLen - 1);
        out[maxLen - 1] = '\0';
        return it != strMap().end();
#endif
    }

    bool putStr(const char* key, const char* val) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.putString(key, val ? val : "") >= 0;
#else
        if (readOnly_) return false;
        strMap()[fullKey(key)] = val ? val : "";
        return true;
#endif
    }

    size_t getBytes(const char* key, void* out, size_t maxLen) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.getBytes(key, out, maxLen);
#else
        auto it = blobMap().find(fullKey(key));
        if (it == blobMap().end() || !out) return 0;
        size_t n = it->second.size() < maxLen ? it->second.size() : maxLen;
        memcpy(out, it->second.data(), n);
        return n;
#endif
    }

    size_t putBytes(const char* key, const void* data, size_t len) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.putBytes(key, data, len);
#else
        if (readOnly_ || !data) return 0;
        const uint8_t* p = static_cast<const uint8_t*>(data);
        blobMap()[fullKey(key)] = std::vector<uint8_t>(p, p + len);
        return len;
#endif
    }

    bool removeKey(const char* key) {
#ifndef CLICKDECK_NATIVE_TEST
        return prefs_.remove(key);
#else
        if (readOnly_) return false;
        std::string fk = fullKey(key);
        u32Map().erase(fk);
        strMap().erase(fk);
        blobMap().erase(fk);
        return true;
#endif
    }

private:
#ifndef CLICKDECK_NATIVE_TEST
    Preferences prefs_;
#else
    std::string ns_;
    bool readOnly_ = false;
    std::string fullKey(const char* k) const { return ns_ + ":" + (k ? k : ""); }
    static std::map<std::string, uint32_t>& u32Map() {
        static std::map<std::string, uint32_t> m;
        return m;
    }
    static std::map<std::string, std::string>& strMap() {
        static std::map<std::string, std::string> m;
        return m;
    }
    static std::map<std::string, std::vector<uint8_t>>& blobMap() {
        static std::map<std::string, std::vector<uint8_t>> m;
        return m;
    }
#endif
};

}  // namespace clickdeck
