#pragma once

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace clickdeck::omnidesk {

inline constexpr size_t kMaxSessions = 8;
inline constexpr size_t kMaxQueryTerms = 12;

struct SessionSlot {
    char token[25];
    uint32_t expiresAtMs;
    bool active;
};

class PinAuthManager {
public:
    void setPin(const char* pin) {
        strncpy(pin_, pin ? pin : "000000", sizeof(pin_) - 1);
        pin_[sizeof(pin_) - 1] = '\0';
    }
    const char* pin() const { return pin_; }

    bool verifyPin(const char* candidate) const {
        if (!candidate) return false;
        size_t a = strlen(pin_), b = strlen(candidate);
        uint8_t diff = static_cast<uint8_t>(a ^ b);
        for (size_t i = 0; i < a && i < b; ++i) {
            diff |= static_cast<uint8_t>(pin_[i] ^ candidate[i]);
        }
        return diff == 0 && a > 0;
    }

    const char* issueToken(uint32_t nowMs, uint32_t seed) {
        size_t slot = 0;
        for (size_t i = 0; i < kMaxSessions; ++i) {
            if (!sessions_[i].active || nowMs >= sessions_[i].expiresAtMs) {
                slot = i;
                break;
            }
        }
        uint32_t r1 = seed ^ (nowMs * 2654435761u);
        uint32_t r2 = (seed >> 7) ^ (nowMs * 2246822519u);
        uint32_t r3 = r1 ^ (r2 << 5);
        snprintf(sessions_[slot].token, sizeof(sessions_[slot].token), "%08x%08x%08x", r1, r2, r3);
        sessions_[slot].expiresAtMs = nowMs + 3600000u;
        sessions_[slot].active = true;
        return sessions_[slot].token;
    }

    bool validateToken(const char* token, uint32_t nowMs) {
        if (!token || !token[0]) return false;
        for (auto& s : sessions_) {
            if (s.active && nowMs < s.expiresAtMs && strcmp(s.token, token) == 0) {
                return true;
            }
        }
        return false;
    }

private:
    char pin_[10] = "482910";
    SessionSlot sessions_[kMaxSessions]{};
};

// Sanitizes a relative web path under a root (e.g. "/www" or "/notes") blocking traversal.
inline bool safeJoinPath(const char* root, const char* reqPath, char* out, size_t cap) {
    if (!root || !reqPath || !out || cap < 8) return false;
    if (strstr(reqPath, "..") != nullptr) return false;
    while (*reqPath == '/') ++reqPath;
    int n = snprintf(out, cap, "%s/%s", root, reqPath);
    return n > 0 && static_cast<size_t>(n) < cap;
}

// Offline keyword-vector (normalized TF-IDF / term overlap) scorer for SD knowledge chunks.
struct QaMatch {
    char source[32];
    char snippet[128];
    float score;
};

inline size_t tokenizeTerms(const char* text, char terms[][16], size_t maxTerms) {
    size_t count = 0;
    size_t i = 0;
    while (text && text[i] && count < maxTerms) {
        while (text[i] && !isalnum(static_cast<unsigned char>(text[i]))) ++i;
        if (!text[i]) break;
        size_t len = 0;
        while (text[i] && isalnum(static_cast<unsigned char>(text[i]))) {
            if (len < 15) terms[count][len++] = static_cast<char>(tolower(static_cast<unsigned char>(text[i])));
            ++i;
        }
        terms[count][len] = '\0';
        if (len >= 2) ++count;
    }
    return count;
}

inline float scoreChunkKeywords(const char qTerms[][16], size_t qCount, const char* chunk) {
    if (qCount == 0 || !chunk || !chunk[0]) return 0.0f;
    char docTerms[48][16]{};
    size_t dCount = tokenizeTerms(chunk, docTerms, 48);
    if (dCount == 0) return 0.0f;

    float score = 0.0f;
    for (size_t qi = 0; qi < qCount; ++qi) {
        uint16_t tf = 0;
        for (size_t di = 0; di < dCount; ++di) {
            if (strcmp(qTerms[qi], docTerms[di]) == 0) ++tf;
        }
        if (tf > 0) {
            // Sublinear TF * length normalization
            score += (1.0f + logf(static_cast<float>(tf))) / sqrtf(static_cast<float>(dCount));
        }
    }
    return score;
}

}  // namespace clickdeck::omnidesk
