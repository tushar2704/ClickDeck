#include <Arduino.h>
#include <ClickDeckCore.h>
#include <esp_random.h>

#include "pixelblade_engine.h"

using namespace clickdeck;
using namespace clickdeck::pixelblade;

namespace {

M5Canvas sCanvas(&M5Cardputer.Display);
DungeonState sGame;
HighScore sTop[5]{};
bool sGameOver = false;
uint32_t sLastFrameMs = 0;

void loadScores() {
    NvsStore nvs;
    if (nvs.begin("clk_pb", true)) {
        nvs.getBytes("top5", sTop, sizeof(sTop));
        nvs.end();
    }
}

void saveScores() {
    NvsStore nvs;
    if (nvs.begin("clk_pb", false)) {
        nvs.putBytes("top5", sTop, sizeof(sTop));
        nvs.end();
    }
}

void startNewRun() {
    sGame = DungeonState{};
    sGame.generateFloor(esp_random(), 1);
    sGameOver = false;
}

void renderFrame() {
    const auto& th = kThemes[0];
    char title[24];
    snprintf(title, sizeof(title), "PB F%u HP:%d", sGame.floor, sGame.hp);
    ui_draw_status_bar(title, th);

    sCanvas.fillSprite(th.bg);
    int camX = static_cast<int>(sGame.px) - kScreenW / 2;
    int camY = static_cast<int>(sGame.py) - kBodyH / 2;

    for (int ty = 0; ty < kMapH; ++ty) {
        for (int tx = 0; tx < kMapW; ++tx) {
            int sx = tx * kTilePx - camX;
            int sy = ty * kTilePx - camY;
            if (sx + kTilePx < 0 || sy + kTilePx < 0 || sx >= kScreenW || sy >= kBodyH) continue;
            uint8_t t = sGame.grid[ty][tx];
            if (t == TileWall) {
                sCanvas.fillRect(sx, sy, kTilePx, kTilePx, th.surface);
                sCanvas.drawRect(sx, sy, kTilePx, kTilePx, th.border);
            } else if (t == TileFloor) {
                sCanvas.fillRect(sx, sy, kTilePx, kTilePx, th.bg);
            } else if (t == TileStairs) {
                sCanvas.fillRect(sx + 2, sy + 2, kTilePx - 4, kTilePx - 4, th.accent_cyan);
            } else if (t == TileChest) {
                sCanvas.fillRect(sx + 3, sy + 4, kTilePx - 6, kTilePx - 8, th.accent_amber);
            }
        }
    }

    for (const auto& e : sGame.enemies) {
        if (!e.active) continue;
        int ex = static_cast<int>(e.x) - camX - 5;
        int ey = static_cast<int>(e.y) - camY - 5;
        sCanvas.fillRect(ex, ey, 10, 10, e.stunTicks > 0 ? th.accent_cyan : th.err);
    }

    int px = static_cast<int>(sGame.px) - camX;
    int py = static_cast<int>(sGame.py) - camY;
    sCanvas.fillCircle(px, py, 5, sGame.parryTicks > 0 ? th.accent_cyan : th.ok);
    if (sGame.slashTicks > 0) {
        sCanvas.drawLine(px, py, px + sGame.dirX * 14, py + sGame.dirY * 14, th.accent_amber);
    }

    sCanvas.setTextColor(th.accent_amber);
    sCanvas.setCursor(4, 3);
    sCanvas.printf("Score:%lu", static_cast<unsigned long>(sGame.score));

    if (sGameOver) {
        sCanvas.fillRect(36, 28, 168, 48, th.surface);
        sCanvas.drawRect(36, 28, 168, 48, th.err);
        sCanvas.setTextColor(th.err);
        sCanvas.setCursor(76, 36);
        sCanvas.print("YOU DIED");
        sCanvas.setTextColor(th.text);
        sCanvas.setCursor(52, 54);
        sCanvas.printf("Best:%lu [Ent]Retry", static_cast<unsigned long>(sTop[0].score));
    }

    sCanvas.pushSprite(0, kBodyY);
}

}  // namespace

void setup() {
    hal_begin("PixelBlade");
    sCanvas.setColorDepth(8);
    sCanvas.createSprite(kScreenW, kBodyH);  // 25,200 bytes (zero-PSRAM safe)
    loadScores();
    startNewRun();
    const KeyHint hints[] = {{"WASD", "Move"}, {"Spc", "Hit"}, {"Shake", "Parry"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 4, kThemes[0]);
}

void loop() {
    uint32_t now = millis();
    if (now - sLastFrameMs < 16) { delay(1); return; }
    sLastFrameMs = now;

    KeyInput k = hal_poll_key();
    if (sGameOver) {
        if (k.action == NavAction::Enter) startNewRun();
        renderFrame();
        return;
    }

    // BMI270 shake-to-parry
    if (hal_imu_shake(2.15f, 400) || k.ch == 'k' || k.ch == 'K') {
        if (sGame.triggerParry()) hal_audio_tone(1480, 45);
    }

    if (k.action == NavAction::Space || k.ch == 'j' || k.ch == 'J') {
        int hits = sGame.triggerSlash();
        hal_audio_tone(hits > 0 ? 720 : 420, 30);
    }

    float dx = 0, dy = 0;
    if (M5Cardputer.Keyboard.isKeyPressed('w') || k.action == NavAction::Up) dy = -3.0f;
    if (M5Cardputer.Keyboard.isKeyPressed('s') || k.action == NavAction::Down) dy = 3.0f;
    if (M5Cardputer.Keyboard.isKeyPressed('a') || k.action == NavAction::Left) dx = -3.0f;
    if (M5Cardputer.Keyboard.isKeyPressed('d') || k.action == NavAction::Right) dx = 3.0f;
    if (dx != 0 || dy != 0) sGame.movePlayer(dx, dy);

    if (sGame.onStairs()) {
        sGame.score += 100 * sGame.floor;
        sGame.generateFloor(esp_random(), sGame.floor + 1);
        hal_audio_tone(1046, 70);
    }

    sGame.stepEnemies();
    if (sGame.hp <= 0) {
        sGameOver = true;
        insertHighScore(sTop, 5, {sGame.score, sGame.floor, sGame.seed});
        saveScores();
        hal_audio_tone(160, 220);
    }

    renderFrame();
}
