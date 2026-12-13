#include <Arduino.h>
#include <ClickDeckCore.h>

#include "cryptray_engine.h"

using namespace clickdeck;
using namespace clickdeck::cryptray;

namespace {

M5Canvas sCanvas(&M5Cardputer.Display);
CryptMap sMap;
int32_t sPosX = 2 * kFpOne + kFpOne / 2;
int32_t sPosY = 2 * kFpOne + kFpOne / 2;
uint8_t sYaw = 0;
bool sShowMap = true;
bool sGyroOn = false;
int sAmmo = 24;
int sHp = 100;
uint32_t sLastMs = 0;
uint32_t sFps = 0;

void tryLoadSdLevel() {
    if (!hal_sd_mount()) return;
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) return;
    File f = SD.open("/cryptray/level1.cmap", FILE_READ);
    if (!f) return;
    char buf[512];
    size_t n = f.readBytes(buf, sizeof(buf) - 1);
    f.close();
    CryptMap tmp;
    if (tmp.parseCmap(buf, n)) sMap = tmp;
}

void render3D() {
    const auto& th = kThemes[0];
    char title[28];
    snprintf(title, sizeof(title), "CR3D HP:%d AM:%d %luFPS", sHp, sAmmo, static_cast<unsigned long>(sFps));
    ui_draw_status_bar(title, th);

    // Ceiling & floor
    sCanvas.fillRect(0, 0, kScreenW, kBodyH / 2, th.bg);
    sCanvas.fillRect(0, kBodyH / 2, kScreenW, kBodyH - kBodyH / 2, th.surface);

    int32_t dirX = fpCos(sYaw);
    int32_t dirY = fpSin(sYaw);
    int32_t planeX = (-dirY * 42) >> 6;  // ~0.66 FOV
    int32_t planeY = (dirX * 42) >> 6;

    for (int x = 0; x < kScreenW; ++x) {
        int32_t camX = ((2 * x - kScreenW) << kFpShift) / kScreenW;
        int32_t rdx = dirX + fpMul(planeX, camX);
        int32_t rdy = dirY + fpMul(planeY, camX);

        RayHit hit = sMap.castRayFp(sPosX, sPosY, rdx, rdy);
        int lineH = static_cast<int>(fpDiv(kBodyH << kFpShift, hit.perpDistFp) >> kFpShift);
        if (lineH > kBodyH * 2) lineH = kBodyH * 2;
        int drawStart = (kBodyH - lineH) / 2;
        if (drawStart < 0) drawStart = 0;
        int drawEnd = (kBodyH + lineH) / 2;
        if (drawEnd >= kBodyH) drawEnd = kBodyH - 1;

        uint16_t col = th.accent_amber;
        if (hit.tileType == 2) col = th.accent_cyan;
        else if (hit.tileType == 3) col = th.err;
        if (hit.side == 1 || (hit.texU & 3) == 0) {
            col = (col >> 1) & 0x7BEF;  // fast RGB565 half-shade
        }
        sCanvas.drawFastVLine(x, drawStart, drawEnd - drawStart + 1, col);
    }

    // Crosshair
    sCanvas.drawFastHLine(kScreenW / 2 - 4, kBodyH / 2, 9, th.ok);
    sCanvas.drawFastVLine(kScreenW / 2, kBodyH / 2 - 4, 9, th.ok);

    // Mini-map overlay
    if (sShowMap) {
        for (int y = 0; y < kMapDim; ++y) {
            for (int x = 0; x < kMapDim; ++x) {
                uint16_t mc = sMap.cells[y][x] ? th.accent_cyan : th.bg;
                sCanvas.fillRect(4 + x * 2, 4 + y * 2, 2, 2, mc);
            }
        }
        sCanvas.fillRect(4 + (sPosX >> kFpShift) * 2, 4 + (sPosY >> kFpShift) * 2, 2, 2, th.accent_amber);
    }

    sCanvas.pushSprite(0, kBodyY);
}

}  // namespace

void setup() {
    hal_begin("CryptRay 3D");
    sCanvas.setColorDepth(8);
    sCanvas.createSprite(kScreenW, kBodyH);
    sMap.loadDefault();
    tryLoadSdLevel();
    sLastMs = millis();
    const KeyHint hints[] = {{"WASD", "Move"}, {"J/L", "Turn"}, {"Spc", "Fire"}, {"M", "Map"}, {"G", "Gyro"}};
    ui_draw_hint_bar(hints, 5, kThemes[0]);
}

void loop() {
    uint32_t now = millis();
    uint32_t dtMs = now - sLastMs;
    if (dtMs < 16) { delay(1); return; }
    sLastMs = now;
    sFps = dtMs > 0 ? (1000 / dtMs) : 60;

    KeyInput k = hal_poll_key();
    if (k.ch == 'm' || k.ch == 'M') sShowMap = !sShowMap;
    if (k.ch == 'g' || k.ch == 'G') sGyroOn = !sGyroOn;
    if (k.action == NavAction::Space && sAmmo > 0) {
        --sAmmo;
        hal_audio_tone(180, 40);
    }

    if (sGyroOn) {
        float gx = 0, gy = 0, gz = 0;
        if (hal_imu_gyro(gx, gy, gz) && fabsf(gz) > 12.0f) {
            sYaw = static_cast<uint8_t>(static_cast<int>(sYaw) + static_cast<int>(gz * 0.08f));
        }
    }

    if (M5Cardputer.Keyboard.isKeyPressed('j') || k.action == NavAction::Left) sYaw -= 4;
    if (M5Cardputer.Keyboard.isKeyPressed('l') || k.action == NavAction::Right) sYaw += 4;

    int32_t fwd = 0;
    if (M5Cardputer.Keyboard.isKeyPressed('w') || k.action == NavAction::Up) fwd = 5200;
    if (M5Cardputer.Keyboard.isKeyPressed('s') || k.action == NavAction::Down) fwd = -5200;

    if (fwd != 0) {
        int32_t nx = sPosX + fpMul(fpCos(sYaw), fwd);
        int32_t ny = sPosY + fpMul(fpSin(sYaw), fwd);
        if (sMap.cells[ny >> kFpShift][nx >> kFpShift] == 0) {
            sPosX = nx;
            sPosY = ny;
        }
    }

    render3D();
}
