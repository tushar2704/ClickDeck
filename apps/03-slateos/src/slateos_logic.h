#pragma once

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace clickdeck::slateos {

inline constexpr size_t kClipboardCap = 4096;

class SharedClipboard {
public:
    void set(const char* text) {
        if (!text) {
            buf_[0] = '\0';
            len_ = 0;
            return;
        }
        size_t n = strlen(text);
        if (n >= kClipboardCap) n = kClipboardCap - 1;
        memcpy(buf_, text, n);
        buf_[n] = '\0';
        len_ = n;
    }

    const char* get() const { return buf_; }
    size_t length() const { return len_; }
    bool empty() const { return len_ == 0; }
    void clear() { buf_[0] = '\0'; len_ = 0; }

private:
    char buf_[kClipboardCap]{};
    size_t len_ = 0;
};

// Clean-room shunting-yard expression evaluator for Calculator applet (+, -, *, /, %, ^, parens).
inline bool evalExpression(const char* expr, double& result) {
    if (!expr) return false;
    double vals[32]{};
    char ops[32]{};
    int vTop = 0, oTop = 0;

    auto prec = [](char op) -> int {
        if (op == '^') return 3;
        if (op == '*' || op == '/' || op == '%') return 2;
        if (op == '+' || op == '-') return 1;
        return 0;
    };
    auto applyOp = [&]() -> bool {
        if (oTop <= 0 || vTop < 2) return false;
        char op = ops[--oTop];
        double b = vals[--vTop];
        double a = vals[--vTop];
        double r = 0.0;
        if (op == '+') r = a + b;
        else if (op == '-') r = a - b;
        else if (op == '*') r = a * b;
        else if (op == '/') { if (b == 0.0) return false; r = a / b; }
        else if (op == '%') { if (b == 0.0) return false; r = fmod(a, b); }
        else if (op == '^') r = pow(a, b);
        else return false;
        vals[vTop++] = r;
        return true;
    };

    const char* p = expr;
    bool expectUnary = true;
    while (*p) {
        if (isspace(static_cast<unsigned char>(*p))) { ++p; continue; }
        if (isdigit(static_cast<unsigned char>(*p)) || *p == '.' || (expectUnary && (*p == '-' || *p == '+'))) {
            char* endPtr = nullptr;
            double v = strtod(p, &endPtr);
            if (endPtr == p || vTop >= 32) return false;
            vals[vTop++] = v;
            p = endPtr;
            expectUnary = false;
        } else if (*p == '(') {
            if (oTop >= 32) return false;
            ops[oTop++] = '(';
            ++p;
            expectUnary = true;
        } else if (*p == ')') {
            while (oTop > 0 && ops[oTop - 1] != '(') {
                if (!applyOp()) return false;
            }
            if (oTop == 0 || ops[oTop - 1] != '(') return false;
            --oTop;
            ++p;
            expectUnary = false;
        } else if (*p == '+' || *p == '-' || *p == '*' || *p == '/' || *p == '%' || *p == '^') {
            char cur = *p;
            while (oTop > 0 && ops[oTop - 1] != '(' &&
                   (prec(ops[oTop - 1]) > prec(cur) || (prec(ops[oTop - 1]) == prec(cur) && cur != '^'))) {
                if (!applyOp()) return false;
            }
            if (oTop >= 32) return false;
            ops[oTop++] = cur;
            ++p;
            expectUnary = true;
        } else {
            return false;
        }
    }
    while (oTop > 0) {
        if (ops[oTop - 1] == '(') return false;
        if (!applyOp()) return false;
    }
    if (vTop != 1) return false;
    result = vals[0];
    return true;
}

// Low-RAM exponential backoff calculator for background Wi-Fi reconnect
struct WifiBackoff {
    uint8_t attempts = 0;
    uint32_t nextAttemptMs = 0;

    uint32_t delayForAttempt(uint8_t att) const {
        if (att == 0) return 15000;
        if (att == 1) return 30000;
        return 60000;
    }

    void onDisconnect(uint32_t nowMs) {
        nextAttemptMs = nowMs + delayForAttempt(attempts);
        if (attempts < 4) ++attempts;
    }

    void onConnected() {
        attempts = 0;
        nextAttemptMs = 0;
    }

    bool shouldRetry(uint32_t nowMs, uint32_t freeHeapBytes) const {
        return freeHeapBytes >= 112640u && nowMs >= nextAttemptMs;
    }
};

}  // namespace clickdeck::slateos
