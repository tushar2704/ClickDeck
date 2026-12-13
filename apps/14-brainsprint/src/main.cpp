#include <Arduino.h>
#include <ClickDeckCore.h>
#include <esp_random.h>

#include "brainsprint_logic.h"

using namespace clickdeck;
using namespace clickdeck::brainsprint;

namespace {

AdaptiveEngine sEng;
Mode sMode = Mode::Sprint;
Problem sCur;
char sInput[16]{};
size_t sInLen = 0;
uint32_t sProbStartMs = 0;
uint32_t sSprintStartMs = 0;
bool sShowStats = false;
SessionStat sHistory[10]{};
uint8_t sHistCount = 0;

void loadStats() {
    NvsStore nvs;
    if (nvs.begin("clk_bs", true)) {
        sHistCount = nvs.getU8("cnt", 0);
        if (sHistCount > 10) sHistCount = 10;
        if (sHistCount > 0) nvs.getBytes("hist", sHistory, sHistCount * sizeof(SessionStat));
        nvs.end();
    }
}

void pushStat() {
    if (sEng.total == 0) return;
    SessionStat st{sEng.correct, sEng.total, static_cast<uint16_t>(sEng.totalMs / sEng.total), sEng.tier};
    if (sHistCount < 10) {
        sHistory[sHistCount++] = st;
    } else {
        for (int i = 1; i < 10; ++i) sHistory[i - 1] = sHistory[i];
        sHistory[9] = st;
    }
    NvsStore nvs;
    if (nvs.begin("clk_bs", false)) {
        nvs.putU8("cnt", sHistCount);
        nvs.putBytes("hist", sHistory, sHistCount * sizeof(SessionStat));
        nvs.end();
    }
}

void nextQ() {
    sCur = sEng.nextProblem(sMode);
    sInLen = 0;
    sInput[0] = '\0';
    sProbStartMs = millis();
}

void startMode(Mode m) {
    sMode = m;
    sEng = AdaptiveEngine{};
    sEng.rng = esp_random() | 1u;
    sSprintStartMs = millis();
    sShowStats = false;
    nextQ();
}

void drawUi() {
    const auto& th = kThemes[0];
    auto& d = M5Cardputer.Display;
    char title[28];
    if (sMode == Mode::Sprint) {
        int rem = 60 - static_cast<int>((millis() - sSprintStartMs) / 1000);
        if (rem < 0) rem = 0;
        snprintf(title, sizeof(title), "Brain T%u S%u %ds", sEng.tier, sEng.streak, rem);
    } else {
        snprintf(title, sizeof(title), "Brain T%u %u%%", sEng.tier, sEng.accuracyPct());
    }
    ui_draw_status_bar(title, th);
    ui_clear_body(th);
    d.setTextSize(1);

    if (sShowStats) {
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(8, kBodyY + 6);
        d.print("Recent Sessions (Accuracy %):");
        for (int i = 0; i < sHistCount; ++i) {
            int pct = sHistory[i].total ? (sHistory[i].correct * 100 / sHistory[i].total) : 0;
            int bh = (pct * 56) / 100;
            int bx = 14 + i * 21;
            d.fillRect(bx, kBodyY + 80 - bh, 14, bh, pct >= 80 ? th.ok : th.accent_cyan);
            d.setTextColor(th.muted, th.bg);
            d.setCursor(bx, kBodyY + 84);
            d.printf("%d", pct);
        }
        const KeyHint hints[] = {{"S", "Back"}, {"Fn+C", "Dim"}};
        ui_draw_hint_bar(hints, 2, th);
        return;
    }

    d.setTextSize(2);
    d.setTextColor(th.accent_amber, th.bg);
    d.setCursor(10, kBodyY + 18);
    d.print(sCur.prompt);

    d.fillRect(10, kBodyY + 50, kScreenW - 20, 26, th.surface);
    d.drawRect(10, kBodyY + 50, kScreenW - 20, 26, th.border);
    d.setTextColor(th.accent_cyan, th.surface);
    d.setCursor(16, kBodyY + 55);
    d.printf("%s%s_", sCur.expectHex ? "0x" : "", sInput);
    d.setTextSize(1);

    const KeyHint hints[] = {{"Ent", "Check"}, {"Tab", "Mode"}, {"S", "Stats"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 4, th);
}

}  // namespace

void setup() {
    hal_begin("BrainSprint");
    loadStats();
    startMode(Mode::Sprint);
    drawUi();
}

void loop() {
    static uint32_t lastSec = 0;
    if (sMode == Mode::Sprint && !sShowStats) {
        uint32_t el = (millis() - sSprintStartMs) / 1000;
        if (el >= 60) {
            pushStat();
            sShowStats = true;
            hal_audio_tone(1046, 120);
            drawUi();
        } else if (el != lastSec) {
            lastSec = el;
            drawUi();
        }
    }

    KeyInput k = hal_poll_key();
    if (k.action == NavAction::None) { delay(8); return; }
    if (k.action == NavAction::ToggleDim || k.action == NavAction::Screenshot) { drawUi(); return; }

    if (k.ch == 's' || k.ch == 'S') {
        sShowStats = !sShowStats;
        drawUi();
        return;
    }
    if (k.action == NavAction::Tab) {
        startMode(static_cast<Mode>((static_cast<int>(sMode) + 1) % 3));
        drawUi();
        return;
    }
    if (sShowStats) return;

    if (k.action == NavAction::Enter && sInLen > 0) {
        bool ok = sEng.submitAnswer(sCur, sInput, millis() - sProbStartMs);
        hal_audio_tone(ok ? static_cast<uint16_t>(523 + sEng.streak * 45) : 180, ok ? 40 : 120);
        nextQ();
    } else if (k.action == NavAction::Backspace && sInLen > 0) {
        sInput[--sInLen] = '\0';
    } else if (k.action == NavAction::Char && sInLen + 1 < sizeof(sInput)) {
        char c = k.ch;
        if ((c >= '0' && c <= '9') || c == '-' || (sCur.expectHex && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))) {
            sInput[sInLen++] = c;
            sInput[sInLen] = '\0';
        }
    }
    drawUi();
}
