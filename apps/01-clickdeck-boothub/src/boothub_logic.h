#pragma once

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace clickdeck::boothub {

inline constexpr uint8_t kEspImageMagic = 0xE9;
inline constexpr uint16_t kEsp32S3ChipId = 0x0009;
inline constexpr size_t kMaxCatalogApps = 24;

struct ImageHeaderCheck {
    bool valid = false;
    uint8_t segment_count = 0;
    uint16_t chip_id = 0;
    uint32_t entry_addr = 0;
    const char* error = nullptr;
};

// Validates 24-byte ESP32-S3 extended image header (esp_image_header_t).
inline ImageHeaderCheck validateEsp32S3ImageHeader(const uint8_t* buf, size_t len, uint32_t fileSize, uint32_t maxSlotBytes) {
    ImageHeaderCheck res{};
    if (!buf || len < 24) {
        res.error = "Header < 24 bytes";
        return res;
    }
    if (fileSize < 1024 || fileSize > maxSlotBytes) {
        res.error = fileSize > maxSlotBytes ? "Exceeds ota_0 slot" : "File too small";
        return res;
    }
    if (buf[0] != kEspImageMagic) {
        res.error = "Bad magic (expected 0xE9)";
        return res;
    }
    uint8_t segs = buf[1];
    if (segs == 0 || segs > 16) {
        res.error = "Invalid segment count";
        return res;
    }
    uint32_t entry = static_cast<uint32_t>(buf[4]) |
                     (static_cast<uint32_t>(buf[5]) << 8) |
                     (static_cast<uint32_t>(buf[6]) << 16) |
                     (static_cast<uint32_t>(buf[7]) << 24);
    uint16_t chipId = static_cast<uint16_t>(buf[12]) |
                      (static_cast<uint16_t>(buf[13]) << 8);
    if (chipId != kEsp32S3ChipId) {
        res.error = "Not an ESP32-S3 image";
        return res;
    }

    res.valid = true;
    res.segment_count = segs;
    res.chip_id = chipId;
    res.entry_addr = entry;
    return res;
}

// Sanitizes a user/uploaded filename into "/apps/<safe>.bin" preventing path traversal.
inline bool sanitizeSdAppPath(const char* rawName, char* outPath, size_t outCap) {
    if (!rawName || !outPath || outCap < 12) return false;

    const char* base = rawName;
    for (const char* p = rawName; *p; ++p) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }
    if (!*base) return false;

    char clean[48];
    size_t j = 0;
    for (size_t i = 0; base[i] && j < sizeof(clean) - 5; ++i) {
        unsigned char c = static_cast<unsigned char>(base[i]);
        if (isalnum(c) || c == '-' || c == '_' || c == '.') {
            clean[j++] = static_cast<char>(c);
        } else if (c == ' ') {
            clean[j++] = '_';
        }
    }
    clean[j] = '\0';

    if (j == 0 || clean[0] == '.' || strstr(clean, "..") != nullptr) return false;

    bool hasBin = (j >= 4 &&
                   tolower(static_cast<unsigned char>(clean[j - 4])) == '.' &&
                   tolower(static_cast<unsigned char>(clean[j - 3])) == 'b' &&
                   tolower(static_cast<unsigned char>(clean[j - 2])) == 'i' &&
                   tolower(static_cast<unsigned char>(clean[j - 1])) == 'n');
    if (!hasBin) {
        if (j + 4 >= sizeof(clean)) return false;
        memcpy(clean + j, ".bin", 5);
    }

    int n = snprintf(outPath, outCap, "/apps/%s", clean);
    return n > 0 && static_cast<size_t>(n) < outCap;
}

inline bool hexDigestEqual(const uint8_t digest[32], const char* hex64) {
    if (!digest || !hex64 || strlen(hex64) != 64) return false;
    uint8_t diff = 0;
    for (size_t i = 0; i < 32; ++i) {
        auto hexVal = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            return -1;
        };
        int h = hexVal(hex64[i * 2]);
        int l = hexVal(hex64[i * 2 + 1]);
        if (h < 0 || l < 0) return false;
        uint8_t expected = static_cast<uint8_t>((h << 4) | l);
        diff |= static_cast<uint8_t>(digest[i] ^ expected);
    }
    return diff == 0;
}

struct OtaCatalogEntry {
    char name[32];
    char version[16];
    char url[128];
    char sha256[65];
    uint32_t size;
};

namespace detail {
inline const char* skipWs(const char* p, const char* end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
    return p;
}

inline const char* findMatchingBrace(const char* openBrace, const char* end) {
    int depth = 0;
    bool inStr = false;
    for (const char* p = openBrace; p < end; ++p) {
        if (*p == '"' && (p == openBrace || *(p - 1) != '\\')) {
            inStr = !inStr;
        } else if (!inStr) {
            if (*p == '{') ++depth;
            else if (*p == '}') {
                --depth;
                if (depth == 0) return p;
            }
        }
    }
    return nullptr;
}

inline bool extractJsonString(const char* objStart, const char* objEnd, const char* key, char* out, size_t outCap) {
    size_t klen = strlen(key);
    for (const char* p = objStart; p + klen + 2 < objEnd; ++p) {
        if (*p == '"' && memcmp(p + 1, key, klen) == 0 && *(p + 1 + klen) == '"') {
            const char* q = skipWs(p + 2 + klen, objEnd);
            if (q < objEnd && *q == ':') {
                q = skipWs(q + 1, objEnd);
                if (q < objEnd && *q == '"') {
                    ++q;
                    size_t j = 0;
                    while (q < objEnd && *q != '"') {
                        if (*q == '\\' && q + 1 < objEnd) ++q;
                        if (j + 1 < outCap) out[j++] = *q;
                        ++q;
                    }
                    out[j] = '\0';
                    return q < objEnd && *q == '"';
                }
            }
        }
    }
    return false;
}

inline bool extractJsonU32(const char* objStart, const char* objEnd, const char* key, uint32_t& out) {
    size_t klen = strlen(key);
    for (const char* p = objStart; p + klen + 2 < objEnd; ++p) {
        if (*p == '"' && memcmp(p + 1, key, klen) == 0 && *(p + 1 + klen) == '"') {
            const char* q = skipWs(p + 2 + klen, objEnd);
            if (q < objEnd && *q == ':') {
                q = skipWs(q + 1, objEnd);
                if (q < objEnd && isdigit(static_cast<unsigned char>(*q))) {
                    char* endPtr = nullptr;
                    unsigned long val = strtoul(q, &endPtr, 10);
                    if (endPtr > q) {
                        out = static_cast<uint32_t>(val);
                        return true;
                    }
                }
            }
        }
    }
    return false;
}
}  // namespace detail

// Parses JSON catalog: {"apps":[{"name":"...","ver":"...","url":"...","sha256":"...","size":12345},...]}
// Zero dynamic heap allocations.
inline size_t parseOtaCatalogJson(const char* json, size_t len, OtaCatalogEntry* out, size_t maxEntries) {
    if (!json || len == 0 || !out || maxEntries == 0) return 0;
    const char* end = json + len;
    const char* arrStart = nullptr;

    for (const char* p = json; p < end; ++p) {
        if (*p == '[') {
            arrStart = p;
            break;
        }
    }
    if (!arrStart) return 0;

    size_t count = 0;
    const char* cur = arrStart + 1;
    while (cur < end && count < maxEntries) {
        cur = detail::skipWs(cur, end);
        if (cur >= end || *cur == ']') break;
        if (*cur == ',') {
            ++cur;
            continue;
        }
        if (*cur != '{') {
            ++cur;
            continue;
        }
        const char* objEnd = detail::findMatchingBrace(cur, end);
        if (!objEnd) break;

        OtaCatalogEntry entry{};
        bool hasName = detail::extractJsonString(cur, objEnd + 1, "name", entry.name, sizeof(entry.name));
        bool hasUrl = detail::extractJsonString(cur, objEnd + 1, "url", entry.url, sizeof(entry.url));
        detail::extractJsonString(cur, objEnd + 1, "ver", entry.version, sizeof(entry.version));
        bool hasSha = detail::extractJsonString(cur, objEnd + 1, "sha256", entry.sha256, sizeof(entry.sha256));
        detail::extractJsonU32(cur, objEnd + 1, "size", entry.size);

        if (hasName && hasUrl && hasSha && strlen(entry.sha256) == 64) {
            out[count++] = entry;
        }
        cur = objEnd + 1;
    }
    return count;
}

}  // namespace clickdeck::boothub
