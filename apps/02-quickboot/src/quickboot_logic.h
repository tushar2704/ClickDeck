#pragma once

#include <ctype.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace clickdeck::quickboot {

inline constexpr size_t kMaxApps = 128;
inline constexpr size_t kMaxFavs = 32;

struct AppEntry {
    char name[48];
    uint32_t size;
    uint32_t name_hash;
    bool favorite;
};

struct FilteredEntry {
    uint16_t index;
    int32_t score;
};

inline uint32_t fnv1a32(const char* s) {
    uint32_t h = 2166136261u;
    for (; s && *s; ++s) {
        h ^= static_cast<uint8_t>(tolower(static_cast<unsigned char>(*s)));
        h *= 16777619u;
    }
    return h;
}

// Returns >= 0 fuzzy match score (higher = better), or -1 if query is not a subsequence.
inline int32_t fuzzyScore(const char* query, const char* target) {
    if (!query || !query[0]) return 0;
    if (!target || !target[0]) return -1;

    int32_t score = 0;
    size_t qi = 0;
    int32_t consec = 0;
    bool prevBoundary = true;

    for (size_t ti = 0; target[ti] != '\0'; ++ti) {
        char tc = static_cast<char>(tolower(static_cast<unsigned char>(target[ti])));
        char qc = static_cast<char>(tolower(static_cast<unsigned char>(query[qi])));

        if (tc == qc) {
            score += 10 + consec * 6;
            if (prevBoundary) score += 12;
            if (ti == 0) score += 8;
            ++consec;
            ++qi;
            if (query[qi] == '\0') {
                // Prefer shorter filenames on tie
                score -= static_cast<int32_t>(strlen(target)) / 4;
                return score < 1 ? 1 : score;
            }
        } else {
            consec = 0;
        }
        prevBoundary = (tc == '-' || tc == '_' || tc == '.' || tc == ' ');
    }
    return -1;
}

inline size_t filterAndSortApps(
    const AppEntry* apps, size_t count, const char* query,
    FilteredEntry* out, size_t maxOut) {
    size_t n = 0;
    for (size_t i = 0; i < count && n < maxOut; ++i) {
        int32_t sc = fuzzyScore(query, apps[i].name);
        if (sc >= 0) {
            int32_t total = sc + (apps[i].favorite ? 1000 : 0);
            out[n++] = {static_cast<uint16_t>(i), total};
        }
    }
    // Simple insertion sort (n <= 128, < 0.2ms on ESP32-S3)
    for (size_t i = 1; i < n; ++i) {
        FilteredEntry key = out[i];
        size_t j = i;
        while (j > 0 && out[j - 1].score < key.score) {
            out[j] = out[j - 1];
            --j;
        }
        out[j] = key;
    }
    return n;
}

inline bool toggleFavHash(uint32_t* hashes, uint8_t& count, uint32_t hash) {
    for (uint8_t i = 0; i < count; ++i) {
        if (hashes[i] == hash) {
            for (uint8_t j = i; j + 1 < count; ++j) hashes[j] = hashes[j + 1];
            --count;
            return false;
        }
    }
    if (count < kMaxFavs) {
        hashes[count++] = hash;
        return true;
    }
    return false;
}

inline bool isFavHash(const uint32_t* hashes, uint8_t count, uint32_t hash) {
    for (uint8_t i = 0; i < count; ++i) {
        if (hashes[i] == hash) return true;
    }
    return false;
}

}  // namespace clickdeck::quickboot
