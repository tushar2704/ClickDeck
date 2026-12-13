#include <Arduino.h>
#include <ClickDeckCore.h>
#include <Wire.h>

#include "advbasic_vm.h"

using namespace clickdeck;
using namespace clickdeck::advbasic;

namespace {

// 16-color CGA-inspired palette mapped to RGB565
constexpr uint16_t kCgaPal[16] = {
    0x0000, 0x0015, 0x0540, 0x0555, 0xA800, 0xA815, 0xAAA0, 0xAD55,
    0x52AA, 0x52BF, 0x57EA, 0x57FF, 0xFAAA, 0xFABF, 0xFFE0, 0xFFFF
};

uint16_t cgaCol(uint16_t idx) { return kCgaPal[idx & 0x0F]; }

constexpr size_t kConsRows = 9;
char sCons[kConsRows][40]{};
size_t sConsCount = 0;
char sCmd[80]{};
size_t sCmdLen = 0;
char sDosDir[64] = "/bas";
bool sGfxMode = false;

void pushLine(const char* s) {
    if (sConsCount < kConsRows) {
        strncpy(sCons[sConsCount++], s, 39);
    } else {
        for (size_t i = 1; i < kConsRows; ++i) memcpy(sCons[i - 1], sCons[i], 40);
        strncpy(sCons[kConsRows - 1], s, 39);
    }
    Serial.println(s);
}

class CardputerBasicHal : public IBasicHal {
public:
    void printText(const char* s) override { pushLine(s); }
    void cls(uint16_t colorIdx) override {
        sGfxMode = true;
        M5Cardputer.Display.fillRect(0, kBodyY, kScreenW, kBodyH, cgaCol(colorIdx));
    }
    void plot(int x, int y, uint16_t c) override {
        sGfxMode = true;
        if (y >= 0 && y < kBodyH) M5Cardputer.Display.drawPixel(x, kBodyY + y, cgaCol(c));
    }
    void line(int x1, int y1, int x2, int y2, uint16_t c) override {
        sGfxMode = true;
        M5Cardputer.Display.drawLine(x1, kBodyY + y1, x2, kBodyY + y2, cgaCol(c));
    }
    void rect(int x, int y, int w, int h, uint16_t c) override {
        sGfxMode = true;
        M5Cardputer.Display.drawRect(x, kBodyY + y, w, h, cgaCol(c));
    }
    void circle(int x, int y, int r, uint16_t c) override {
        sGfxMode = true;
        M5Cardputer.Display.drawCircle(x, kBodyY + y, r, cgaCol(c));
    }
    void drawText(int x, int y, const char* s, uint16_t c) override {
        sGfxMode = true;
        M5Cardputer.Display.setTextColor(cgaCol(c));
        M5Cardputer.Display.setCursor(x, kBodyY + y);
        M5Cardputer.Display.print(s);
    }
    void sound(uint16_t freqHz, uint32_t ms) override {
        hal_audio_tone(freqHz, ms);
        delay(ms > 500 ? 500 : ms);
    }
    void readImu(double& ax, double& ay, double& az) override {
        float fx = 0, fy = 0, fz = 0;
        hal_imu_accel(fx, fy, fz);
        ax = fx; ay = fy; az = fz;
    }
    int readGrove(uint8_t addr, uint8_t reg) override {
        M5Cardputer.Ex_I2C.begin();
        uint8_t val = 0;
        if (M5Cardputer.Ex_I2C.readRegister(addr, reg, &val, 1, 100000)) {
            return val;
        }
        return -1;
    }
    int batteryPct() override { return hal_update_battery(); }
    uint32_t millisNow() override { return millis(); }
    char pollKeyChar() override {
        KeyInput k = hal_poll_key();
        return k.ch;
    }
    bool checkBreak() override {
        M5Cardputer.update();
        auto& ks = M5Cardputer.Keyboard.keysState();
        return M5Cardputer.Keyboard.isPressed() && ks.ctrl &&
               !ks.word.empty() && (ks.word[0] == 'c' || ks.word[0] == 'C');
    }
};

BasicVm sVm;
CardputerBasicHal sHal;

void drawShell() {
    const auto& th = kThemes[0];
    ui_draw_status_bar("RetroDOS+BASIC", th);
    if (!sGfxMode) {
        ui_clear_body(th);
        auto& d = M5Cardputer.Display;
        d.setTextSize(1);
        for (size_t i = 0; i < sConsCount; ++i) {
            d.setTextColor(th.text, th.bg);
            d.setCursor(4, kBodyY + 3 + static_cast<int16_t>(i) * 10);
            d.print(sCons[i]);
        }
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(4, kBodyY + 94);
        d.printf("SD:%s> ", sDosDir);
        d.setTextColor(th.accent_cyan, th.bg);
        d.print(sCmd);
        d.print("_");
    }
    const KeyHint hints[] = {{"Ent", "Exec"}, {"RUN", "Basic"}, {"Ctrl+C", "Brk"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 4, th);
}

bool saveBas(const char* name) {
    if (!hal_sd_mount()) { pushLine("No microSD"); return false; }
    char path[96];
    snprintf(path, sizeof(path), "%s/%s", sDosDir, name);
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) return false;
    if (!SD.exists(sDosDir)) SD.mkdir(sDosDir);
    File f = SD.open(path, FILE_WRITE);
    if (!f) { pushLine("Save failed"); return false; }
    for (size_t i = 0; i < sVm.lineCount(); ++i) {
        const auto* l = sVm.lineAt(i);
        if (l) f.printf("%u %s\n", l->num, l->text);
    }
    f.close();
    pushLine("Saved OK");
    return true;
}

bool loadBas(const char* name) {
    if (!hal_sd_mount()) { pushLine("No microSD"); return false; }
    char path[96];
    snprintf(path, sizeof(path), "%s/%s", sDosDir, name);
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) return false;
    File f = SD.open(path, FILE_READ);
    if (!f) { pushLine("File not found"); return false; }
    sVm.clearProgram();
    while (f.available()) {
        String line = f.readStringUntil('\n');
        line.trim();
        if (line.length() > 0 && isdigit(static_cast<unsigned char>(line[0]))) {
            char* rest = nullptr;
            unsigned long num = strtoul(line.c_str(), &rest, 10);
            if (rest && num > 0 && num <= 65535) sVm.setLine(static_cast<uint16_t>(num), rest);
        }
    }
    f.close();
    pushLine("Loaded OK");
    return true;
}

void execDosOrBasic(const char* raw) {
    while (*raw == ' ') ++raw;
    if (!*raw) return;

    if (isdigit(static_cast<unsigned char>(raw[0]))) {
        char* rest = nullptr;
        unsigned long num = strtoul(raw, &rest, 10);
        if (num > 0 && num <= 65535) sVm.setLine(static_cast<uint16_t>(num), rest ? rest : "");
        return;
    }

    if (strcasecmp(raw, "VER") == 0) {
        pushLine("RetroDOS 1.0 + AdvBASIC VM");
    } else if (strcasecmp(raw, "CLS") == 0) {
        sGfxMode = false;
        sConsCount = 0;
    } else if (strcasecmp(raw, "NEW") == 0) {
        sVm.clearProgram();
        pushLine("Program cleared");
    } else if (strcasecmp(raw, "LIST") == 0) {
        sGfxMode = false;
        for (size_t i = 0; i < sVm.lineCount(); ++i) {
            const auto* l = sVm.lineAt(i);
            if (l) {
                char buf[96];
                snprintf(buf, sizeof(buf), "%u %s", l->num, l->text);
                pushLine(buf);
            }
        }
    } else if (strcasecmp(raw, "RUN") == 0) {
        sGfxMode = false;
        sVm.run(sHal);
    } else if (strncasecmp(raw, "SAVE ", 5) == 0) {
        saveBas(raw + 5);
    } else if (strncasecmp(raw, "LOAD ", 5) == 0) {
        loadBas(raw + 5);
    } else if (strcasecmp(raw, "DIR") == 0) {
        if (!hal_sd_mount()) { pushLine("No microSD"); return; }
        ScopedSpiLock lock(kPinSdCs);
        if (!lock.acquired()) return;
        File d = SD.open(sDosDir);
        if (!d || !d.isDirectory()) { pushLine("Missing dir"); return; }
        while (true) {
            File f = d.openNextFile();
            if (!f) break;
            char buf[48];
            snprintf(buf, sizeof(buf), "%-22.22s %6lu", f.name(), static_cast<unsigned long>(f.size()));
            pushLine(buf);
            f.close();
        }
        d.close();
    } else if (strcasecmp(raw, "HELP") == 0) {
        pushLine("DOS: DIR LIST RUN NEW SAVE LOAD CLS");
        pushLine("HW: PLOT LINE RECT CIRCLE PLAY IMU BATT");
    } else {
        if (!sVm.execImmediate(raw, sHal)) {
            pushLine("Syntax / Runtime Error");
        }
    }
}

}  // namespace

void setup() {
    hal_begin("RetroDOS+BASIC");
    hal_sd_mount();
    pushLine("RetroDOS 1.0 + AdvBASIC");
    pushLine("Type HELP or enter 10 PRINT ...");
    drawShell();
}

void loop() {
    KeyInput k = hal_poll_key();
    if (k.action == NavAction::None) {
        delay(8);
        return;
    }

    if (k.action == NavAction::ToggleDim || k.action == NavAction::Screenshot) {
        drawShell();
        return;
    }

    if (sGfxMode && k.action == NavAction::Back) {
        sGfxMode = false;
        drawShell();
        return;
    }

    if (k.action == NavAction::Enter) {
        sCmd[sCmdLen] = '\0';
        pushLine(sCmd);
        execDosOrBasic(sCmd);
        sCmdLen = 0;
        sCmd[0] = '\0';
    } else if (k.action == NavAction::Backspace && sCmdLen > 0) {
        sCmd[--sCmdLen] = '\0';
    } else if (k.action == NavAction::Char && sCmdLen + 1 < sizeof(sCmd)) {
        sCmd[sCmdLen++] = k.ch;
        sCmd[sCmdLen] = '\0';
    }
    drawShell();
}
