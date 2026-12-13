#include <Arduino.h>
#include <ClickDeckCore.h>
#include <time.h>

#include "nanopet_logic.h"

using namespace clickdeck;
using namespace clickdeck::nanopet;

namespace {

RTC_DATA_ATTR uint32_t sRtcLastSec = 0;
PetState sPet;
StepDetector sStepDet;
uint32_t sLastTickMs = 0;
uint32_t sLastSaveMs = 0;
char sToast[40] = "NanoPet Ready";

void savePetNvs() {
    NvsStore nvs;
    if (nvs.begin("clk_np", false)) {
        nvs.putBytes("pet", &sPet, sizeof(sPet));
        nvs.putU32("epoch", static_cast<uint32_t>(time(nullptr)));
        nvs.end();
    }
}

void loadPetNvs() {
    NvsStore nvs;
    if (nvs.begin("clk_np", true)) {
        nvs.getBytes("pet", &sPet, sizeof(sPet));
        uint32_t prev = nvs.getU32("epoch", 0);
        uint32_t now = static_cast<uint32_t>(time(nullptr));
        if (prev > 0 && now > prev && (now - prev) < 86400u * 7u) {
            sPet.advanceSeconds(now - prev);
        } else if (sRtcLastSec > 0 && now > sRtcLastSec) {
            sPet.advanceSeconds(now - sRtcLastSec);
        }
        nvs.end();
    }
}

bool backupToSd() {
    if (!hal_sd_mount()) { snprintf(sToast, sizeof(sToast), "No microSD"); return false; }
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) return false;
    if (!SD.exists("/nanopet")) SD.mkdir("/nanopet");
    File f = SD.open("/nanopet/save.json", FILE_WRITE);
    if (!f) return false;
    f.printf("{\"stage\":%u,\"hunger\":%u,\"happy\":%u,\"energy\":%u,\"hygiene\":%u,\"coins\":%u,\"steps\":%lu,\"age\":%lu}\n",
             static_cast<unsigned>(sPet.stage), sPet.hunger, sPet.happy, sPet.energy, sPet.hygiene,
             sPet.coins, static_cast<unsigned long>(sPet.steps), static_cast<unsigned long>(sPet.ageSec));
    f.close();
    snprintf(sToast, sizeof(sToast), "Saved /nanopet/save.json");
    return true;
}

void drawBar(int16_t x, int16_t y, const char* lbl, uint8_t val, uint16_t col, const ThemePalette& th) {
    auto& d = M5Cardputer.Display;
    d.setTextColor(th.muted, th.bg);
    d.setCursor(x, y);
    d.printf("%-4s", lbl);
    d.drawRect(x + 30, y, 76, 8, th.border);
    int w = (val * 72) / 100;
    if (w > 0) d.fillRect(x + 32, y + 2, w, 4, col);
}

void drawPetUi() {
    const auto& th = kThemes[0];
    const char* sNames[] = {"Egg", "Hatchling", "Spark", "CyberCat"};
    char title[28];
    snprintf(title, sizeof(title), "Pet:%s $%u", sNames[static_cast<int>(sPet.stage)], sPet.coins);
    ui_draw_status_bar(title, th);
    ui_clear_body(th);

    auto& d = M5Cardputer.Display;
    // Pet sprite box on left
    d.fillRoundRect(10, kBodyY + 8, 86, 72, 6, th.surface);
    d.drawRoundRect(10, kBodyY + 8, 86, 72, 6, th.border);
    int cx = 53, cy = kBodyY + 42 + ((millis() / 500) % 2 ? -2 : 2);
    if (sPet.stage == Stage::Egg) {
        d.fillEllipse(cx, cy, 14, 18, th.accent_amber);
    } else {
        d.fillCircle(cx, cy, 16, sPet.sleeping ? th.muted : th.accent_cyan);
        d.fillCircle(cx - 5, cy - 4, 2, th.bg);
        d.fillCircle(cx + 5, cy - 4, 2, th.bg);
        d.drawFastHLine(cx - 4, cy + 5, 9, th.bg);
    }
    if (sPet.sleeping) {
        d.setTextColor(th.accent_amber, th.surface);
        d.setCursor(68, kBodyY + 14);
        d.print("Zzz");
    }

    drawBar(108, kBodyY + 10, "Food", sPet.hunger, th.accent_amber, th);
    drawBar(108, kBodyY + 26, "Joy", sPet.happy, th.ok, th);
    drawBar(108, kBodyY + 42, "Engy", sPet.energy, th.accent_cyan, th);
    drawBar(108, kBodyY + 58, "Cln", sPet.hygiene, th.text, th);

    d.setTextColor(th.accent_cyan, th.bg);
    d.setCursor(108, kBodyY + 74);
    d.printf("Steps: %lu", static_cast<unsigned long>(sPet.steps));
    d.setTextColor(th.muted, th.bg);
    d.setCursor(10, kBodyY + 88);
    d.print(sToast);

    const KeyHint hints[] = {{"1", "Feed"}, {"2", "Play"}, {"3", "Clean"}, {"4", "Sleep"}, {"5", "SD"}};
    ui_draw_hint_bar(hints, 5, th);
}

}  // namespace

void setup() {
    hal_begin("NanoPet");
    loadPetNvs();
    sLastTickMs = millis();
    sLastSaveMs = millis();
    drawPetUi();
}

void loop() {
    uint32_t now = millis();
    float ax = 0, ay = 0, az = 0;
    if (hal_imu_accel(ax, ay, az) && sStepDet.feedSample(ax, ay, az, now)) {
        sPet.onStep();
    }

    if (now - sLastTickMs >= 1000) {
        sLastTickMs = now;
        sPet.advanceSeconds(1);
        sRtcLastSec = static_cast<uint32_t>(time(nullptr));
        if (sPet.hunger < 20) hal_audio_tone(520, 40);
        drawPetUi();
    }

    if (now - sLastSaveMs >= 30000) {
        sLastSaveMs = now;
        savePetNvs();
    }

    KeyInput k = hal_poll_key();
    if (k.action != NavAction::None) {
        if (k.ch == '1') { sPet.feed(); hal_audio_tone(880, 40); }
        else if (k.ch == '2') { sPet.play(); hal_audio_tone(1046, 50); }
        else if (k.ch == '3') { sPet.clean(); hal_audio_tone(1240, 40); }
        else if (k.ch == '4') { sPet.sleeping = !sPet.sleeping; }
        else if (k.ch == '5') { backupToSd(); }
        savePetNvs();
        drawPetUi();
    }
    delay(20);
}
