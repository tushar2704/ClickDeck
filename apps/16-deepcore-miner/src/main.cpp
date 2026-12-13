#include <Arduino.h>
#include <ClickDeckCore.h>
#include <esp_random.h>

#include "deepcore_engine.h"

using namespace clickdeck;
using namespace clickdeck::deepcore;

namespace {

M5Canvas sCanvas(&M5Cardputer.Display);
MineWorld sMine;
bool sShopOpen = false;
uint8_t sSlot = 1;
char sMsg[36] = "Dig down!";

void saveSlot(uint8_t slot) {
    if (!hal_sd_mount()) { snprintf(sMsg, sizeof(sMsg), "No microSD"); return; }
    char path[32];
    snprintf(path, sizeof(path), "/deepcore/slot%u.bin", slot);
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) return;
    if (!SD.exists("/deepcore")) SD.mkdir("/deepcore");
    File f = SD.open(path, FILE_WRITE);
    if (f) {
        f.write(reinterpret_cast<const uint8_t*>(&sMine.st), sizeof(sMine.st));
        f.close();
        snprintf(sMsg, sizeof(sMsg), "Saved Slot %u", slot);
    }
}

void loadSlot(uint8_t slot) {
    if (!hal_sd_mount()) return;
    char path[32];
    snprintf(path, sizeof(path), "/deepcore/slot%u.bin", slot);
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired() || !SD.exists(path)) return;
    File f = SD.open(path, FILE_READ);
    if (f && f.size() == sizeof(MinerSave)) {
        MinerSave tmp{};
        f.read(reinterpret_cast<uint8_t*>(&tmp), sizeof(tmp));
        if (tmp.magic == 0x44434D31u) sMine.st = tmp;
    }
    if (f) f.close();
}

uint16_t tileColor(uint8_t t, const ThemePalette& th) {
    switch (t) {
        case Dirt: return rgb565(0x6B, 0x4C, 0x35);
        case Basalt: return th.surface_alt;
        case Coal: return rgb565(0x30, 0x34, 0x3A);
        case Copper: return rgb565(0xD9, 0x77, 0x36);
        case Gold: return th.accent_amber;
        case Sapphire: return th.accent_cyan;
        case CoreShard: return th.err;
        case Bedrock: return th.muted;
        default: return th.bg;
    }
}

void drawMine() {
    const auto& th = kThemes[0];
    char title[28];
    snprintf(title, sizeof(title), "DC %dm $%lu B%u/%u", sMine.st.py * 5,
             static_cast<unsigned long>(sMine.st.credits), sMine.st.bag, sMine.st.bagCap);
    ui_draw_status_bar(title, th);

    sCanvas.fillSprite(th.bg);
    if (sShopOpen) {
        sCanvas.setTextColor(th.accent_amber);
        sCanvas.setCursor(10, 10);
        sCanvas.printf("SURFACE SHOP ($%lu)", static_cast<unsigned long>(sMine.st.credits));
        sCanvas.setTextColor(th.text);
        sCanvas.setCursor(10, 28);
        sCanvas.printf("[1] Torch Rad (%u) - $100", sMine.st.torchRad);
        sCanvas.setCursor(10, 44);
        sCanvas.printf("[2] Pack Cap (%u)  - $120", sMine.st.bagCap);
        sCanvas.setCursor(10, 60);
        sCanvas.printf("[3] Seismic (%u)   - $80", sMine.st.charges);
        sCanvas.setTextColor(th.accent_cyan);
        sCanvas.setCursor(10, 82);
        sCanvas.print("[U] Close Shop");
    } else {
        int camY = sMine.st.py - 4;
        if (camY < 0) camY = 0;
        if (camY > kMineH - 9) camY = kMineH - 9;
        for (int y = camY; y < camY + 9 && y < kMineH; ++y) {
            for (int x = 0; x < kMineW; ++x) {
                int sx = x * 12, sy = (y - camY) * 11;
                if (!sMine.inTorchLight(x, y)) {
                    sCanvas.fillRect(sx, sy, 12, 11, th.bg);
                    continue;
                }
                uint8_t t = sMine.st.grid[y][x];
                if (t != Empty) sCanvas.fillRect(sx, sy, 11, 10, tileColor(t, th));
            }
        }
        sCanvas.fillRect(sMine.st.px * 12 + 2, (sMine.st.py - camY) * 11 + 1, 8, 8, th.ok);
        sCanvas.setTextColor(th.accent_cyan);
        sCanvas.setCursor(4, 2);
        sCanvas.printf("C4:%u | %s", sMine.st.charges, sMsg);
    }
    sCanvas.pushSprite(0, kBodyY);
}

}  // namespace

void setup() {
    hal_begin("DeepCore");
    sCanvas.setColorDepth(8);
    sCanvas.createSprite(kScreenW, kBodyH);
    sMine.generate(esp_random());
    loadSlot(sSlot);
    const KeyHint hints[] = {{"WASD", "Dig"}, {"Shake", "Blast"}, {"U", "Shop"}, {"S", "Save"}};
    ui_draw_hint_bar(hints, 4, kThemes[0]);
    drawMine();
}

void loop() {
    if (!sShopOpen && hal_imu_shake(2.2f, 500)) {
        if (sMine.detonateSeismic()) {
            hal_audio_tone(120, 140);
            snprintf(sMsg, sizeof(sMsg), "BOOM!");
            drawMine();
        }
    }

    KeyInput k = hal_poll_key();
    if (k.action == NavAction::None) { delay(12); return; }

    if (k.ch == 'u' || k.ch == 'U') {
        sShopOpen = !sShopOpen;
    } else if (sShopOpen) {
        if (k.ch == '1' || k.ch == '2' || k.ch == '3') {
            bool ok = sMine.buyUpgrade(static_cast<uint8_t>(k.ch - '1'));
            hal_audio_tone(ok ? 1046 : 220, 40);
        }
    } else {
        int dx = 0, dy = 0;
        if (k.ch == 'w' || k.action == NavAction::Up) dy = -1;
        else if (k.ch == 's' || k.action == NavAction::Down) dy = 1;
        else if (k.ch == 'a' || k.action == NavAction::Left) dx = -1;
        else if (k.ch == 'd' || k.action == NavAction::Right) dx = 1;
        else if (k.ch == 'b' || k.ch == 'B') {
            if (sMine.detonateSeismic()) hal_audio_tone(120, 140);
        } else if (k.ch == 'k' || k.ch == 'K') {
            saveSlot(sSlot);
        }
        if ((dx || dy) && sMine.moveOrDig(dx, dy)) hal_audio_tone(320, 15);
    }
    drawMine();
}
