#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace clickdeck::brainsprint {

enum class Mode : uint8_t { Sprint = 0, Zen = 1, Programmer = 2 };

struct Problem {
    char prompt[40];
    int32_t answer;
    bool expectHex;
};

struct SessionStat {
    uint16_t correct;
    uint16_t total;
    uint16_t avgMs;
    uint8_t peakTier;
};

class AdaptiveEngine {
public:
    uint8_t tier = 1;
    uint16_t streak = 0;
    uint16_t correct = 0;
    uint16_t total = 0;
    uint32_t totalMs = 0;
    uint32_t rng = 0x517CC1B7u;

    Problem nextProblem(Mode m) {
        Problem p{};
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        int maxVal = 9 + tier * 8;
        int32_t a = static_cast<int32_t>((rng % static_cast<uint32_t>(maxVal)) + 2);
        int32_t b = static_cast<int32_t>(((rng >> 8) % static_cast<uint32_t>(maxVal)) + 2);

        if (m == Mode::Programmer) {
            uint32_t kind = (rng >> 16) % 3;
            uint8_t x = static_cast<uint8_t>((rng % (15 + tier * 20)) + 1);
            uint8_t y = static_cast<uint8_t>(((rng >> 4) % 15) + 1);
            if (kind == 0) {
                snprintf(p.prompt, sizeof(p.prompt), "DEC %u -> HEX?", x);
                p.answer = x;
                p.expectHex = true;
            } else if (kind == 1) {
                snprintf(p.prompt, sizeof(p.prompt), "0x%X -> DEC?", x);
                p.answer = x;
                p.expectHex = false;
            } else {
                snprintf(p.prompt, sizeof(p.prompt), "0x%X ^ 0x%X = 0x?", x, y);
                p.answer = x ^ y;
                p.expectHex = true;
            }
            return p;
        }

        uint32_t op = (rng >> 16) % (tier >= 3 ? 3 : 2);
        if (op == 0) {
            snprintf(p.prompt, sizeof(p.prompt), "%ld + %ld = ?", static_cast<long>(a), static_cast<long>(b));
            p.answer = a + b;
        } else if (op == 1) {
            if (a < b) { int32_t t = a; a = b; b = t; }
            snprintf(p.prompt, sizeof(p.prompt), "%ld - %ld = ?", static_cast<long>(a), static_cast<long>(b));
            p.answer = a - b;
        } else {
            int32_t ma = (a % (4 + tier)) + 2;
            int32_t mb = (b % (4 + tier)) + 2;
            snprintf(p.prompt, sizeof(p.prompt), "%ld * %ld = ?", static_cast<long>(ma), static_cast<long>(mb));
            p.answer = ma * mb;
        }
        return p;
    }

    bool submitAnswer(const Problem& p, const char* input, uint32_t elapsedMs) {
        if (!input || !input[0]) return false;
        char* endPtr = nullptr;
        long val = strtol(input, &endPtr, p.expectHex ? 16 : 10);
        if (endPtr == input) return false;

        ++total;
        totalMs += elapsedMs;
        if (val == p.answer) {
            ++correct;
            ++streak;
            if (streak % 3 == 0 && tier < 10) ++tier;
            return true;
        }
        streak = 0;
        if (tier > 1) --tier;
        return false;
    }

    uint8_t accuracyPct() const {
        return total == 0 ? 0 : static_cast<uint8_t>((correct * 100u) / total);
    }
};

}  // namespace clickdeck::brainsprint
