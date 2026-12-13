#pragma once

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace clickdeck::advbasic {

inline constexpr size_t kMaxLines = 128;
inline constexpr size_t kLineCap = 80;
inline constexpr size_t kMaxStack = 16;
inline constexpr size_t kArrCap = 32;

struct BasicLine {
    uint16_t num;
    char text[kLineCap];
    bool used;
};

struct ForFrame {
    uint8_t varIdx;
    double endVal;
    double stepVal;
    int returnLineIdx;
};

// Hardware abstraction callbacks so AdvBASIC VM runs both on Cardputer-Adv and native host tests.
struct IBasicHal {
    virtual ~IBasicHal() = default;
    virtual void printText(const char* s) = 0;
    virtual void cls(uint16_t colorIdx) = 0;
    virtual void plot(int x, int y, uint16_t c) = 0;
    virtual void line(int x1, int y1, int x2, int y2, uint16_t c) = 0;
    virtual void rect(int x, int y, int w, int h, uint16_t c) = 0;
    virtual void circle(int x, int y, int r, uint16_t c) = 0;
    virtual void drawText(int x, int y, const char* s, uint16_t c) = 0;
    virtual void sound(uint16_t freqHz, uint32_t ms) = 0;
    virtual void readImu(double& ax, double& ay, double& az) = 0;
    virtual int readGrove(uint8_t addr, uint8_t reg) = 0;
    virtual int batteryPct() = 0;
    virtual uint32_t millisNow() = 0;
    virtual char pollKeyChar() = 0;
    virtual bool checkBreak() = 0;
};

// Converts MML note (e.g. "C4", "F#4", "A4") to Hz. Returns 0 for rest/invalid.
inline uint16_t noteToHz(char note, bool sharp, int octave) {
    int semi = -1;
    switch (toupper(static_cast<unsigned char>(note))) {
        case 'C': semi = 0; break;
        case 'D': semi = 2; break;
        case 'E': semi = 4; break;
        case 'F': semi = 5; break;
        case 'G': semi = 7; break;
        case 'A': semi = 9; break;
        case 'B': semi = 11; break;
        default: return 0;
    }
    if (sharp) ++semi;
    int midi = (octave + 1) * 12 + semi;
    double hz = 440.0 * pow(2.0, (midi - 69) / 12.0);
    return static_cast<uint16_t>(hz + 0.5);
}

class BasicVm {
public:
    void clearProgram() {
        for (auto& l : lines_) l.used = false;
        resetVars();
    }

    void resetVars() {
        memset(vars_, 0, sizeof(vars_));
        memset(arrays_, 0, sizeof(arrays_));
        forTop_ = 0;
        gosubTop_ = 0;
    }

    bool setLine(uint16_t num, const char* code) {
        while (code && *code == ' ') ++code;
        if (!code || !*code) {
            for (auto& l : lines_) {
                if (l.used && l.num == num) { l.used = false; return true; }
            }
            return true;
        }
        for (auto& l : lines_) {
            if (l.used && l.num == num) {
                strncpy(l.text, code, kLineCap - 1);
                l.text[kLineCap - 1] = '\0';
                return true;
            }
        }
        for (auto& l : lines_) {
            if (!l.used) {
                l.used = true;
                l.num = num;
                strncpy(l.text, code, kLineCap - 1);
                l.text[kLineCap - 1] = '\0';
                sortLines();
                return true;
            }
        }
        return false;
    }

    size_t lineCount() const {
        size_t n = 0;
        for (const auto& l : lines_) if (l.used) ++n;
        return n;
    }

    const BasicLine* lineAt(size_t idx) const {
        size_t c = 0;
        for (const auto& l : lines_) {
            if (l.used) {
                if (c == idx) return &l;
                ++c;
            }
        }
        return nullptr;
    }

    bool run(IBasicHal& hal, uint32_t maxSteps = 50000) {
        resetVars();
        int pc = nextUsedLine(-1);
        uint32_t steps = 0;
        while (pc >= 0 && steps < maxSteps) {
            if (hal.checkBreak()) {
                hal.printText("BREAK");
                return false;
            }
            int nextPc = nextUsedLine(pc);
            bool jump = false;
            if (!execStmt(lines_[pc].text, pc, nextPc, jump, hal)) {
                return false;
            }
            pc = jump ? nextPc : nextUsedLine(pc);
            ++steps;
        }
        return true;
    }

    bool execImmediate(const char* stmt, IBasicHal& hal) {
        int nextPc = -1;
        bool jump = false;
        return execStmt(stmt, -1, nextPc, jump, hal);
    }

    double getVar(char c) const {
        int idx = toupper(static_cast<unsigned char>(c)) - 'A';
        return (idx >= 0 && idx < 26) ? vars_[idx] : 0.0;
    }

private:
    BasicLine lines_[kMaxLines]{};
    double vars_[26]{};
    double arrays_[26][kArrCap]{};
    ForFrame forStack_[kMaxStack]{};
    int forTop_ = 0;
    int gosubStack_[kMaxStack]{};
    int gosubTop_ = 0;
    uint32_t rng_ = 0x12345678u;

    void sortLines() {
        for (size_t i = 0; i < kMaxLines; ++i) {
            if (!lines_[i].used) continue;
            for (size_t j = i + 1; j < kMaxLines; ++j) {
                if (lines_[j].used && lines_[j].num < lines_[i].num) {
                    BasicLine tmp = lines_[i];
                    lines_[i] = lines_[j];
                    lines_[j] = tmp;
                }
            }
        }
    }

    int nextUsedLine(int after) const {
        for (int i = after + 1; i < static_cast<int>(kMaxLines); ++i) {
            if (lines_[i].used) return i;
        }
        return -1;
    }

    int findLineByNum(uint16_t num) const {
        for (int i = 0; i < static_cast<int>(kMaxLines); ++i) {
            if (lines_[i].used && lines_[i].num == num) return i;
        }
        return -1;
    }

    static void skipWs(const char*& p) {
        while (*p == ' ' || *p == '\t') ++p;
    }

    static bool matchKw(const char*& p, const char* kw) {
        skipWs(p);
        size_t len = strlen(kw);
        for (size_t i = 0; i < len; ++i) {
            if (toupper(static_cast<unsigned char>(p[i])) != kw[i]) return false;
        }
        if (isalnum(static_cast<unsigned char>(p[len])) || p[len] == '_') return false;
        p += len;
        return true;
    }

    double evalExpr(const char*& p, IBasicHal& hal) {
        double v = evalRel(p, hal);
        skipWs(p);
        return v;
    }

    double evalRel(const char*& p, IBasicHal& hal) {
        double lhs = evalAdd(p, hal);
        skipWs(p);
        if (p[0] == '<' && p[1] == '=') { p += 2; return lhs <= evalAdd(p, hal) ? 1.0 : 0.0; }
        if (p[0] == '>' && p[1] == '=') { p += 2; return lhs >= evalAdd(p, hal) ? 1.0 : 0.0; }
        if (p[0] == '<' && p[1] == '>') { p += 2; return lhs != evalAdd(p, hal) ? 1.0 : 0.0; }
        if (*p == '=') { ++p; return lhs == evalAdd(p, hal) ? 1.0 : 0.0; }
        if (*p == '<') { ++p; return lhs < evalAdd(p, hal) ? 1.0 : 0.0; }
        if (*p == '>') { ++p; return lhs > evalAdd(p, hal) ? 1.0 : 0.0; }
        return lhs;
    }

    double evalAdd(const char*& p, IBasicHal& hal) {
        double v = evalMul(p, hal);
        while (true) {
            skipWs(p);
            if (*p == '+') { ++p; v += evalMul(p, hal); }
            else if (*p == '-') { ++p; v -= evalMul(p, hal); }
            else break;
        }
        return v;
    }

    double evalMul(const char*& p, IBasicHal& hal) {
        double v = evalAtom(p, hal);
        while (true) {
            skipWs(p);
            if (*p == '*') { ++p; v *= evalAtom(p, hal); }
            else if (*p == '/') { ++p; double d = evalAtom(p, hal); v = (d != 0.0) ? (v / d) : 0.0; }
            else if (*p == '%') { ++p; double d = evalAtom(p, hal); v = (d != 0.0) ? fmod(v, d) : 0.0; }
            else break;
        }
        return v;
    }

    double evalAtom(const char*& p, IBasicHal& hal) {
        skipWs(p);
        if (*p == '-') { ++p; return -evalAtom(p, hal); }
        if (*p == '+') { ++p; return evalAtom(p, hal); }
        if (*p == '(') {
            ++p;
            double v = evalExpr(p, hal);
            skipWs(p);
            if (*p == ')') ++p;
            return v;
        }
        if (isdigit(static_cast<unsigned char>(*p)) || *p == '.') {
            char* endPtr = nullptr;
            double v = strtod(p, &endPtr);
            p = endPtr;
            return v;
        }
        if (matchKw(p, "BATT")) { skipParens(p); return hal.batteryPct(); }
        if (matchKw(p, "MILLIS")) { skipParens(p); return static_cast<double>(hal.millisNow()); }
        if (matchKw(p, "RND")) {
            skipWs(p);
            int maxN = 100;
            if (*p == '(') { ++p; maxN = static_cast<int>(evalExpr(p, hal)); skipWs(p); if (*p == ')') ++p; }
            rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
            return maxN > 0 ? static_cast<double>(rng_ % static_cast<uint32_t>(maxN)) : 0.0;
        }
        if (matchKw(p, "GROVE_READ")) {
            skipWs(p);
            int addr = 0, reg = 0;
            if (*p == '(') {
                ++p;
                addr = static_cast<int>(evalExpr(p, hal));
                skipWs(p); if (*p == ',') ++p;
                reg = static_cast<int>(evalExpr(p, hal));
                skipWs(p); if (*p == ')') ++p;
            }
            return hal.readGrove(static_cast<uint8_t>(addr), static_cast<uint8_t>(reg));
        }
        if (isalpha(static_cast<unsigned char>(*p))) {
            int idx = toupper(static_cast<unsigned char>(*p++)) - 'A';
            skipWs(p);
            if (*p == '(') {
                ++p;
                int ai = static_cast<int>(evalExpr(p, hal));
                skipWs(p); if (*p == ')') ++p;
                if (idx >= 0 && idx < 26 && ai >= 0 && ai < static_cast<int>(kArrCap)) {
                    return arrays_[idx][ai];
                }
                return 0.0;
            }
            return (idx >= 0 && idx < 26) ? vars_[idx] : 0.0;
        }
        return 0.0;
    }

    static void skipParens(const char*& p) {
        skipWs(p);
        if (*p == '(') {
            ++p;
            skipWs(p);
            if (*p == ')') ++p;
        }
    }

    static void parseQuoted(const char*& p, char* out, size_t cap) {
        skipWs(p);
        size_t j = 0;
        if (*p == '"') {
            ++p;
            while (*p && *p != '"') {
                if (j + 1 < cap) out[j++] = *p;
                ++p;
            }
            if (*p == '"') ++p;
        }
        out[j] = '\0';
    }

    static void skipComma(const char*& p) {
        skipWs(p);
        if (*p == ',') ++p;
    }

    bool execStmt(const char* p, int curPc, int& nextPc, bool& jump, IBasicHal& hal) {
        skipWs(p);
        if (!*p || matchKw(p, "REM") || *p == '\'') return true;
        if (matchKw(p, "END") || matchKw(p, "STOP")) { nextPc = -1; jump = true; return true; }

        if (matchKw(p, "CLS")) {
            skipWs(p);
            uint16_t c = (*p) ? static_cast<uint16_t>(evalExpr(p, hal)) : 0;
            hal.cls(c);
            return true;
        }
        if (matchKw(p, "PRINT")) {
            char line[96]{};
            size_t pos = 0;
            while (*p) {
                skipWs(p);
                if (!*p) break;
                if (*p == '"') {
                    char str[64];
                    parseQuoted(p, str, sizeof(str));
                    pos += snprintf(line + pos, sizeof(line) - pos, "%s", str);
                } else if (matchKw(p, "KEY$")) {
                    skipParens(p);
                    char kc = hal.pollKeyChar();
                    if (kc && pos + 2 < sizeof(line)) line[pos++] = kc;
                } else {
                    double v = evalExpr(p, hal);
                    pos += snprintf(line + pos, sizeof(line) - pos, "%.6g", v);
                }
                skipWs(p);
                if (*p == ';' || *p == ',') { ++p; if (pos + 1 < sizeof(line)) line[pos++] = ' '; }
                else break;
            }
            line[pos] = '\0';
            hal.printText(line);
            return true;
        }
        if (matchKw(p, "PLOT")) {
            int x = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int y = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            uint16_t c = static_cast<uint16_t>(evalExpr(p, hal));
            hal.plot(x, y, c);
            return true;
        }
        if (matchKw(p, "LINE")) {
            int x1 = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int y1 = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int x2 = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int y2 = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            uint16_t c = static_cast<uint16_t>(evalExpr(p, hal));
            hal.line(x1, y1, x2, y2, c);
            return true;
        }
        if (matchKw(p, "RECT")) {
            int x = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int y = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int w = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int h = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            uint16_t c = static_cast<uint16_t>(evalExpr(p, hal));
            hal.rect(x, y, w, h, c);
            return true;
        }
        if (matchKw(p, "CIRCLE")) {
            int x = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int y = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int r = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            uint16_t c = static_cast<uint16_t>(evalExpr(p, hal));
            hal.circle(x, y, r, c);
            return true;
        }
        if (matchKw(p, "TEXT")) {
            int x = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            int y = static_cast<int>(evalExpr(p, hal)); skipComma(p);
            char s[48]; parseQuoted(p, s, sizeof(s)); skipComma(p);
            uint16_t c = static_cast<uint16_t>(evalExpr(p, hal));
            hal.drawText(x, y, s, c);
            return true;
        }
        if (matchKw(p, "SOUND")) {
            uint16_t f = static_cast<uint16_t>(evalExpr(p, hal)); skipComma(p);
            uint32_t ms = static_cast<uint32_t>(evalExpr(p, hal));
            hal.sound(f, ms);
            return true;
        }
        if (matchKw(p, "PLAY")) {
            char mml[64];
            parseQuoted(p, mml, sizeof(mml));
            for (size_t i = 0; mml[i];) {
                char n = mml[i++];
                bool sh = (mml[i] == '#');
                if (sh) ++i;
                int oct = 4;
                if (isdigit(static_cast<unsigned char>(mml[i]))) oct = mml[i++] - '0';
                uint16_t hz = noteToHz(n, sh, oct);
                if (hz > 0) hal.sound(hz, 120);
            }
            return true;
        }
        if (matchKw(p, "IMU")) {
            skipWs(p); if (*p == '(') ++p;
            skipWs(p); int ia = toupper(static_cast<unsigned char>(*p++)) - 'A'; skipComma(p);
            skipWs(p); int ib = toupper(static_cast<unsigned char>(*p++)) - 'A'; skipComma(p);
            skipWs(p); int ic = toupper(static_cast<unsigned char>(*p++)) - 'A';
            double ax = 0, ay = 0, az = 0;
            hal.readImu(ax, ay, az);
            if (ia >= 0 && ia < 26) vars_[ia] = ax;
            if (ib >= 0 && ib < 26) vars_[ib] = ay;
            if (ic >= 0 && ic < 26) vars_[ic] = az;
            return true;
        }
        if (matchKw(p, "GOTO")) {
            uint16_t target = static_cast<uint16_t>(evalExpr(p, hal));
            nextPc = findLineByNum(target);
            jump = true;
            return nextPc >= 0;
        }
        if (matchKw(p, "GOSUB")) {
            uint16_t target = static_cast<uint16_t>(evalExpr(p, hal));
            if (gosubTop_ >= static_cast<int>(kMaxStack)) return false;
            gosubStack_[gosubTop_++] = nextUsedLine(curPc);
            nextPc = findLineByNum(target);
            jump = true;
            return nextPc >= 0;
        }
        if (matchKw(p, "RETURN")) {
            if (gosubTop_ <= 0) return false;
            nextPc = gosubStack_[--gosubTop_];
            jump = true;
            return true;
        }
        if (matchKw(p, "IF")) {
            double cond = evalExpr(p, hal);
            if (matchKw(p, "THEN") && cond != 0.0) {
                skipWs(p);
                if (isdigit(static_cast<unsigned char>(*p))) {
                    uint16_t target = static_cast<uint16_t>(evalExpr(p, hal));
                    nextPc = findLineByNum(target);
                    jump = true;
                    return nextPc >= 0;
                }
                return execStmt(p, curPc, nextPc, jump, hal);
            }
            return true;
        }
        if (matchKw(p, "FOR")) {
            skipWs(p);
            int vIdx = toupper(static_cast<unsigned char>(*p++)) - 'A';
            skipWs(p); if (*p == '=') ++p;
            double startVal = evalExpr(p, hal);
            if (!matchKw(p, "TO")) return false;
            double endVal = evalExpr(p, hal);
            double stepVal = matchKw(p, "STEP") ? evalExpr(p, hal) : 1.0;
            if (vIdx < 0 || vIdx >= 26 || forTop_ >= static_cast<int>(kMaxStack)) return false;
            vars_[vIdx] = startVal;
            forStack_[forTop_++] = {static_cast<uint8_t>(vIdx), endVal, stepVal, nextUsedLine(curPc)};
            return true;
        }
        if (matchKw(p, "NEXT")) {
            if (forTop_ <= 0) return false;
            auto& f = forStack_[forTop_ - 1];
            vars_[f.varIdx] += f.stepVal;
            bool cont = f.stepVal >= 0 ? (vars_[f.varIdx] <= f.endVal) : (vars_[f.varIdx] >= f.endVal);
            if (cont) {
                nextPc = f.returnLineIdx;
                jump = true;
            } else {
                --forTop_;
            }
            return true;
        }
        if (matchKw(p, "DIM")) {
            return true;  // Static arrays pre-allocated per variable A..Z
        }
        matchKw(p, "LET");
        skipWs(p);
        if (isalpha(static_cast<unsigned char>(*p))) {
            int vIdx = toupper(static_cast<unsigned char>(*p++)) - 'A';
            skipWs(p);
            if (*p == '(') {
                ++p;
                int ai = static_cast<int>(evalExpr(p, hal));
                skipWs(p); if (*p == ')') ++p;
                skipWs(p); if (*p == '=') ++p;
                double val = evalExpr(p, hal);
                if (vIdx >= 0 && vIdx < 26 && ai >= 0 && ai < static_cast<int>(kArrCap)) arrays_[vIdx][ai] = val;
                return true;
            }
            if (*p == '=') {
                ++p;
                double val = evalExpr(p, hal);
                if (vIdx >= 0 && vIdx < 26) vars_[vIdx] = val;
                return true;
            }
        }
        return false;
    }
};

}  // namespace clickdeck::advbasic
