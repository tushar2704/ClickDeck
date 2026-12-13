#include <Arduino.h>
#include <ClickDeckCore.h>

#include "neonhorizon_engine.h"

using namespace clickdeck;
using namespace clickdeck::neonhorizon;

namespace {

M5Canvas sCanvas(&M5Cardputer.Display);
RacerState sRacer;
GhostSample sRecGhost[kMaxGhostSamples]{};
size_t sRecCount = 0;
GhostSample sBestGhost[kMaxGhostSamples]{};
size_t sBestCount = 0;
bool sTiltMode = false;
float sZeroAx = 0.0f;
uint32_t sLastMs = 0;
uint32_t sLastGhostMs = 0;
uint32_t sLastAudioMs = 0;

void loadGhostFromSd() {
    if (!hal_sd_mount()) return;
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) return;
    File f = SD.open("/neonhorizon/ghost.bin", FILE_READ);
    if (!f) return;
    size_t bytes = f.read(reinterpret_cast<uint8_t*>(sBestGhost), sizeof(sBestGhost));
    sBestCount = bytes / sizeof(GhostSample);
    f.close();
}

void saveGhostToSd() {
    if (sRecCount == 0 || !hal_sd_mount()) return;
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) return;
    if (!SD.exists("/neonhorizon")) SD.mkdir("/neonhorizon");
    File f = SD.open("/neonhorizon/ghost.bin", FILE_WRITE);
    if (f) {
        f.write(reinterpret_cast<const uint8_t*>(sRecGhost), sRecCount * sizeof(GhostSample));
        f.close();
    }
}

void renderRoad() {
    const auto& th = kThemes[0];
    char title[24];
    snprintf(title, sizeof(title), "NH L%u %3dKMH", sRacer.lap, static_cast<int>(sRacer.speed));
    ui_draw_status_bar(title, th);

    sCanvas.fillSprite(th.bg);
    const int horizonY = 34;

    // Horizon skyline glow
    sCanvas.drawFastHLine(0, horizonY, kScreenW, th.accent_cyan);
    for (int y = horizonY + 1; y < kBodyH; ++y) {
        float p = static_cast<float>(y - horizonY) / static_cast<float>(kBodyH - horizonY);
        float z = 1.0f / (p + 0.05f);
        float roadCenter = 0.5f + sRacer.curve * powf(1.0f - p, 2.0f) * 0.38f - sRacer.playerX * p * 0.45f;
        float halfW = (0.06f + p * 0.42f);

        int lx = static_cast<int>((roadCenter - halfW) * kScreenW);
        int rx = static_cast<int>((roadCenter + halfW) * kScreenW);
        int stripe = (static_cast<int>(z + sRacer.distance * 0.25f) & 2) ? 1 : 0;

        sCanvas.drawFastHLine(0, y, kScreenW, stripe ? th.surface : th.bg);
        if (rx > lx) {
            sCanvas.drawFastHLine(lx - 4, y, 4, stripe ? th.accent_amber : th.err);
            sCanvas.drawFastHLine(rx, y, 4, stripe ? th.accent_amber : th.err);
            sCanvas.drawFastHLine(lx, y, rx - lx, th.surface_alt);
            if (stripe) sCanvas.drawFastHLine((lx + rx) / 2 - 1, y, 2, th.accent_cyan);
        }
    }

    // Ghost marker if recorded
    if (sBestCount > 0) {
        size_t gi = (sRacer.lapMs / 100) % sBestCount;
        float gx = static_cast<float>(sBestGhost[gi].playerX_q8) / 256.0f;
        int sx = kScreenW / 2 + static_cast<int>((gx - sRacer.playerX) * 55.0f);
        sCanvas.fillRect(sx - 6, kBodyH - 28, 12, 7, th.accent_cyan);
    }

    // Player hover-car
    sCanvas.fillTriangle(120, kBodyH - 18, 108, kBodyH - 5, 132, kBodyH - 5, th.accent_amber);

    sCanvas.setTextColor(th.text);
    sCanvas.setCursor(4, 3);
    sCanvas.printf("Lap %.1fs | Best %.1fs | %s", sRacer.lapMs / 1000.0f, sRacer.bestLapMs / 1000.0f, sTiltMode ? "TILT" : "KEYS");
    sCanvas.pushSprite(0, kBodyY);
}

}  // namespace

void setup() {
    hal_begin("NeonHorizon");
    sCanvas.setColorDepth(8);
    sCanvas.createSprite(kScreenW, kBodyH);
    loadGhostFromSd();
    sLastMs = millis();
    const KeyHint hints[] = {{"WASD", "Drive"}, {"M", "Tilt"}, {"C", "Zero"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 4, kThemes[0]);
}

void loop() {
    uint32_t now = millis();
    if (now - sLastMs < 25) { delay(1); return; }
    float dt = static_cast<float>(now - sLastMs) / 1000.0f;
    sLastMs = now;

    KeyInput k = hal_poll_key();
    if (k.ch == 'm' || k.ch == 'M') sTiltMode = !sTiltMode;
    if (k.ch == 'c' || k.ch == 'C') { float ay, az; hal_imu_accel(sZeroAx, ay, az); }

    float steer = 0.0f;
    if (sTiltMode) {
        float ax = 0, ay = 0, az = 0;
        if (hal_imu_accel(ax, ay, az)) {
            float d = ax - sZeroAx;
            if (fabsf(d) > 0.08f) steer = d * 1.8f;
        }
    }
    if (M5Cardputer.Keyboard.isKeyPressed('a') || k.action == NavAction::Left) steer = -1.0f;
    if (M5Cardputer.Keyboard.isKeyPressed('d') || k.action == NavAction::Right) steer = 1.0f;
    bool accel = M5Cardputer.Keyboard.isKeyPressed('w') || M5Cardputer.Keyboard.isKeyPressed(' ') || sTiltMode;
    bool brake = M5Cardputer.Keyboard.isKeyPressed('s');

    uint16_t prevLap = sRacer.lap;
    uint32_t prevBest = sRacer.bestLapMs;
    sRacer.step(dt, steer, accel, brake);

    if (now - sLastGhostMs >= 100 && sRecCount < kMaxGhostSamples) {
        sLastGhostMs = now;
        sRecGhost[sRecCount++] = {static_cast<int16_t>(sRacer.playerX * 256.0f), static_cast<uint16_t>(sRacer.distance)};
    }
    if (sRacer.lap > prevLap) {
        if (sRacer.bestLapMs != prevBest) {
            memcpy(sBestGhost, sRecGhost, sRecCount * sizeof(GhostSample));
            sBestCount = sRecCount;
            saveGhostToSd();
        }
        sRecCount = 0;
    }

    if (now - sLastAudioMs > 70 && sRacer.speed > 10.0f) {
        sLastAudioMs = now;
        hal_audio_tone(static_cast<uint16_t>(90 + sRacer.speed * 2.2f), 45, 50);
    }

    renderRoad();
}
