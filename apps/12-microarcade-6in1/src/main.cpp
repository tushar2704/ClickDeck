#include <Arduino.h>
#include <ClickDeckCore.h>
#include <esp_random.h>
#include <math.h>

#include "microarcade_logic.h"

using namespace clickdeck;
using namespace clickdeck::microarcade;

namespace {

M5Canvas sCanvas(&M5Cardputer.Display);
int sActiveGame = -1;  // -1 = 6-in-1 Menu
uint32_t sBest[6]{};
uint32_t sScore = 0;
uint32_t sLastTickMs = 0;
uint32_t sRng = 0xACE12345u;

// Shared union-like active game states (never stacked in RAM)
uint8_t sTetBoard[16][10]{};
int sTetX = 4, sTetY = 0, sTetKind = 0;
uint8_t sBag[7]{}, sBagIdx = 7;

float sPadX = 100, sBallX = 120, sBallY = 50, sBallVx = 2.0f, sBallVy = -2.0f;
float sAiPadX = 100;
bool sBricks[4][10]{};
bool sTiltPaddle = false;

float sFlyY = 50, sFlyVy = 0;
int sPipeX[3] = {120, 200, 280}, sPipeGapY[3] = {45, 60, 38};

uint16_t sGrid2048[4][4]{};

struct Rock { float x, y, vx, vy, r; bool active; };
struct Bullet { float x, y, vx, vy; uint8_t ttl; };
float sShipX = 120, sShipY = 52, sShipVx = 0, sShipVy = 0, sShipAng = 0;
Rock sRocks[12]{};
Bullet sBullets[6]{};

void loadBest() {
    NvsStore nvs;
    if (nvs.begin("clk_ma6", true)) { nvs.getBytes("best6", sBest, sizeof(sBest)); nvs.end(); }
}

void saveBest(int g) {
    if (g >= 0 && g < 6 && sScore > sBest[g]) {
        sBest[g] = sScore;
        NvsStore nvs;
        if (nvs.begin("clk_ma6", false)) { nvs.putBytes("best6", sBest, sizeof(sBest)); nvs.end(); }
    }
}

void spawn2048Tile() {
    int empties[16][2]{};
    int n = 0;
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            if (sGrid2048[r][c] == 0) { empties[n][0] = r; empties[n][1] = c; ++n; }
    if (n > 0) {
        int pick = esp_random() % n;
        sGrid2048[empties[pick][0]][empties[pick][1]] = (esp_random() % 10 == 0) ? 4 : 2;
    }
}

void initGame(int g) {
    sActiveGame = g;
    sScore = 0;
    sLastTickMs = millis();
    if (g == 0) {
        memset(sTetBoard, 0, sizeof(sTetBoard));
        sBagIdx = 7;
        fill7Bag(sBag, sRng);
        sTetKind = sBag[0];
        sBagIdx = 1;
        sTetX = 4; sTetY = 0;
    } else if (g == 1 || g == 2) {
        sPadX = 100; sAiPadX = 100;
        sBallX = 120; sBallY = 60; sBallVx = 2.1f; sBallVy = -2.1f;
        memset(sBricks, 1, sizeof(sBricks));
    } else if (g == 3) {
        sFlyY = 50; sFlyVy = 0;
        for (int i = 0; i < 3; ++i) { sPipeX[i] = 140 + i * 85; sPipeGapY[i] = 30 + (esp_random() % 40); }
    } else if (g == 4) {
        memset(sGrid2048, 0, sizeof(sGrid2048));
        spawn2048Tile();
        spawn2048Tile();
    } else if (g == 5) {
        sShipX = 120; sShipY = 52; sShipVx = 0; sShipVy = 0; sShipAng = 0;
        memset(sBullets, 0, sizeof(sBullets));
        for (int i = 0; i < 6; ++i) {
            sRocks[i] = {static_cast<float>(esp_random() % 240), static_cast<float>(esp_random() % 105),
                         ((esp_random() % 20) - 10) * 0.12f, ((esp_random() % 20) - 10) * 0.12f, 11.0f, true};
        }
        for (int i = 6; i < 12; ++i) sRocks[i].active = false;
    }
}

void drawMenu() {
    const auto& th = kThemes[0];
    ui_draw_status_bar("MicroArcade 6-in-1", th);
    sCanvas.fillSprite(th.bg);
    const char* names[6] = {"1.Blocks", "2.Bounce", "3.Breaker", "4.Flyer", "5.2048", "6.Astroids"};
    for (int i = 0; i < 6; ++i) {
        int col = i % 2, row = i / 2;
        int x = 8 + col * 114, y = 6 + row * 32;
        sCanvas.fillRoundRect(x, y, 108, 28, 4, th.surface);
        sCanvas.drawRoundRect(x, y, 108, 28, 4, th.border);
        sCanvas.setTextColor(th.accent_amber);
        sCanvas.setCursor(x + 6, y + 5);
        sCanvas.print(names[i]);
        sCanvas.setTextColor(th.accent_cyan);
        sCanvas.setCursor(x + 6, y + 16);
        sCanvas.printf("Best: %lu", static_cast<unsigned long>(sBest[i]));
    }
    sCanvas.pushSprite(0, kBodyY);
    const KeyHint hints[] = {{"1-6", "Play"}, {"Esc", "Menu"}, {"M", "Mute"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 4, th);
}

void stepAndDrawGame(const KeyInput& k) {
    const auto& th = kThemes[0];
    char title[28];
    snprintf(title, sizeof(title), "G%d Score:%lu", sActiveGame + 1, static_cast<unsigned long>(sScore));
    ui_draw_status_bar(title, th);
    sCanvas.fillSprite(th.bg);

    if (sActiveGame == 0) {
        // Falling Blocks (6x6 cells centered)
        static uint32_t lastDrop = 0;
        if (k.action == NavAction::Left || k.ch == 'a') { if (sTetX > 0 && !sTetBoard[sTetY][sTetX - 1]) --sTetX; }
        if (k.action == NavAction::Right || k.ch == 'd') { if (sTetX < 9 && !sTetBoard[sTetY][sTetX + 1]) ++sTetX; }
        if (millis() - lastDrop > 260 || k.action == NavAction::Down || k.ch == 's') {
            lastDrop = millis();
            if (sTetY + 1 < 16 && !sTetBoard[sTetY + 1][sTetX]) {
                ++sTetY;
            } else {
                sTetBoard[sTetY][sTetX] = static_cast<uint8_t>((sTetKind % 5) + 1);
                int clr = clearFullLines(sTetBoard);
                if (clr > 0) { sScore += static_cast<uint32_t>(clr * 100); hal_audio_tone(1046, 50); }
                if (sBagIdx >= 7) { fill7Bag(sBag, sRng); sBagIdx = 0; }
                sTetKind = sBag[sBagIdx++];
                sTetX = 4; sTetY = 0;
                if (sTetBoard[0][4]) { saveBest(0); initGame(0); }
            }
        }
        int ox = 90;
        sCanvas.drawRect(ox - 1, 2, 62, 98, th.border);
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 10; ++x)
                if (sTetBoard[y][x] || (x == sTetX && y == sTetY))
                    sCanvas.fillRect(ox + x * 6, 3 + y * 6, 5, 5, (x == sTetX && y == sTetY) ? th.accent_amber : th.accent_cyan);
    } else if (sActiveGame == 1 || sActiveGame == 2) {
        // Paddle Bounce (1) & Brick Breaker with BMI270 Tilt (2)
        if (k.ch == 't' || k.ch == 'T') sTiltPaddle = !sTiltPaddle;
        if (sTiltPaddle && sActiveGame == 2) {
            float ax = 0, ay = 0, az = 0;
            if (hal_imu_accel(ax, ay, az)) sPadX += ax * 5.0f;
        }
        if (M5Cardputer.Keyboard.isKeyPressed('a') || k.action == NavAction::Left) sPadX -= 4.5f;
        if (M5Cardputer.Keyboard.isKeyPressed('d') || k.action == NavAction::Right) sPadX += 4.5f;
        if (sPadX < 0) sPadX = 0;
        if (sPadX > kScreenW - 42) sPadX = kScreenW - 42;

        sBallX += sBallVx; sBallY += sBallVy;
        if (sBallX <= 3 || sBallX >= kScreenW - 3) { sBallVx = -sBallVx; hal_audio_tone(500, 15); }
        if (sActiveGame == 1) {
            sAiPadX += (sBallX - 21 - sAiPadX) * 0.12f;
            if (circleRectHit(sBallX, sBallY, 3, sAiPadX, 4, 42, 5)) { sBallVy = fabsf(sBallVy); hal_audio_tone(700, 20); }
            if (sBallY < 0) { sScore += 50; sBallX = 120; sBallY = 50; }
            sCanvas.fillRect(static_cast<int>(sAiPadX), 4, 42, 5, th.err);
        } else {
            if (sBallY <= 3) sBallVy = fabsf(sBallVy);
            for (int r = 0; r < 4; ++r) {
                for (int c = 0; c < 10; ++c) {
                    if (!sBricks[r][c]) continue;
                    int bx = 6 + c * 23, by = 6 + r * 9;
                    if (circleRectHit(sBallX, sBallY, 3, bx, by, 20, 7)) {
                        sBricks[r][c] = false;
                        sBallVy = -sBallVy;
                        sScore += 20;
                        hal_audio_tone(920, 20);
                    }
                    if (sBricks[r][c]) sCanvas.fillRect(bx, by, 20, 7, (r & 1) ? th.accent_amber : th.accent_cyan);
                }
            }
        }
        if (circleRectHit(sBallX, sBallY, 3, sPadX, kBodyH - 10, 42, 5)) { sBallVy = -fabsf(sBallVy); ++sScore; hal_audio_tone(640, 20); }
        if (sBallY > kBodyH) { saveBest(sActiveGame); initGame(sActiveGame); }
        sCanvas.fillRect(static_cast<int>(sPadX), kBodyH - 10, 42, 5, th.ok);
        sCanvas.fillCircle(static_cast<int>(sBallX), static_cast<int>(sBallY), 3, th.text);
    } else if (sActiveGame == 3) {
        // Gravity Flyer
        if (k.action == NavAction::Space || k.ch == 'w' || hal_imu_shake(2.0f, 180)) {
            sFlyVy = -3.2f;
            hal_audio_tone(780, 15);
        }
        sFlyVy += 0.25f;
        sFlyY += sFlyVy;
        for (int i = 0; i < 3; ++i) {
            sPipeX[i] -= 2;
            if (sPipeX[i] < -16) { sPipeX[i] = 240; sPipeGapY[i] = 22 + (esp_random() % 45); ++sScore; }
            sCanvas.fillRect(sPipeX[i], 0, 14, sPipeGapY[i], th.accent_cyan);
            sCanvas.fillRect(sPipeX[i], sPipeGapY[i] + 34, 14, kBodyH, th.accent_cyan);
            if (40 >= sPipeX[i] && 40 <= sPipeX[i] + 14 && (sFlyY < sPipeGapY[i] || sFlyY > sPipeGapY[i] + 34)) {
                saveBest(3); initGame(3);
            }
        }
        if (sFlyY < 0 || sFlyY > kBodyH) { saveBest(3); initGame(3); }
        sCanvas.fillCircle(40, static_cast<int>(sFlyY), 4, th.accent_amber);
    } else if (sActiveGame == 4) {
        // 2048 Merge
        bool moved = false;
        auto slideDir = [&](int dir) {
            for (int r = 0; r < 4; ++r) {
                uint16_t row[4]{};
                for (int c = 0; c < 4; ++c) {
                    if (dir == 0) row[c] = sGrid2048[r][c];
                    else if (dir == 1) row[c] = sGrid2048[r][3 - c];
                    else if (dir == 2) row[c] = sGrid2048[c][r];
                    else row[c] = sGrid2048[3 - c][r];
                }
                uint16_t before[4]; memcpy(before, row, sizeof(row));
                sScore += slideMergeRow(row);
                if (memcmp(before, row, sizeof(row)) != 0) moved = true;
                for (int c = 0; c < 4; ++c) {
                    if (dir == 0) sGrid2048[r][c] = row[c];
                    else if (dir == 1) sGrid2048[r][3 - c] = row[c];
                    else if (dir == 2) sGrid2048[c][r] = row[c];
                    else sGrid2048[3 - c][r] = row[c];
                }
            }
            if (moved) { spawn2048Tile(); saveBest(4); hal_audio_tone(880, 20); }
        };
        if (k.action == NavAction::Left || k.ch == 'a') slideDir(0);
        else if (k.action == NavAction::Right || k.ch == 'd') slideDir(1);
        else if (k.action == NavAction::Up || k.ch == 'w') slideDir(2);
        else if (k.action == NavAction::Down || k.ch == 's') slideDir(3);

        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c) {
                int x = 60 + c * 30, y = 4 + r * 24;
                sCanvas.fillRect(x, y, 27, 21, sGrid2048[r][c] ? th.surface_alt : th.surface);
                sCanvas.drawRect(x, y, 27, 21, th.border);
                if (sGrid2048[r][c]) {
                    sCanvas.setTextColor(th.accent_amber);
                    sCanvas.setCursor(x + 3, y + 7);
                    sCanvas.printf("%u", sGrid2048[r][c]);
                }
            }
    } else if (sActiveGame == 5) {
        // Vector Asteroids
        if (M5Cardputer.Keyboard.isKeyPressed('a') || k.action == NavAction::Left) sShipAng -= 0.14f;
        if (M5Cardputer.Keyboard.isKeyPressed('d') || k.action == NavAction::Right) sShipAng += 0.14f;
        if (M5Cardputer.Keyboard.isKeyPressed('w') || k.action == NavAction::Up) {
            sShipVx += cosf(sShipAng) * 0.25f; sShipVy += sinf(sShipAng) * 0.25f;
        }
        if (k.action == NavAction::Space) {
            for (auto& b : sBullets) if (b.ttl == 0) {
                b = {sShipX, sShipY, cosf(sShipAng) * 4.5f, sinf(sShipAng) * 4.5f, 35};
                hal_audio_tone(1200, 15);
                break;
            }
        }
        sShipX = fmodf(sShipX + sShipVx + kScreenW, kScreenW);
        sShipY = fmodf(sShipY + sShipVy + kBodyH, kBodyH);
        sShipVx *= 0.98f; sShipVy *= 0.98f;

        for (auto& b : sBullets) {
            if (b.ttl == 0) continue;
            --b.ttl;
            b.x = fmodf(b.x + b.vx + kScreenW, kScreenW);
            b.y = fmodf(b.y + b.vy + kBodyH, kBodyH);
            sCanvas.fillCircle(static_cast<int>(b.x), static_cast<int>(b.y), 1, th.accent_amber);
            for (auto& rk : sRocks) {
                if (!rk.active) continue;
                float dx = b.x - rk.x, dy = b.y - rk.y;
                if (dx * dx + dy * dy < rk.r * rk.r) {
                    rk.active = false; b.ttl = 0; sScore += 30; hal_audio_tone(400, 25);
                    break;
                }
            }
        }
        for (auto& rk : sRocks) {
            if (!rk.active) continue;
            rk.x = fmodf(rk.x + rk.vx + kScreenW, kScreenW);
            rk.y = fmodf(rk.y + rk.vy + kBodyH, kBodyH);
            sCanvas.drawCircle(static_cast<int>(rk.x), static_cast<int>(rk.y), static_cast<int>(rk.r), th.accent_cyan);
            float dx = sShipX - rk.x, dy = sShipY - rk.y;
            if (dx * dx + dy * dy < (rk.r + 4) * (rk.r + 4)) { saveBest(5); initGame(5); }
        }
        sCanvas.drawTriangle(
            static_cast<int>(sShipX + cosf(sShipAng) * 7), static_cast<int>(sShipY + sinf(sShipAng) * 7),
            static_cast<int>(sShipX + cosf(sShipAng + 2.4f) * 5), static_cast<int>(sShipY + sinf(sShipAng + 2.4f) * 5),
            static_cast<int>(sShipX + cosf(sShipAng - 2.4f) * 5), static_cast<int>(sShipY + sinf(sShipAng - 2.4f) * 5),
            th.ok);
    }

    sCanvas.pushSprite(0, kBodyY);
}

}  // namespace

void setup() {
    hal_begin("MicroArcade");
    sCanvas.setColorDepth(8);
    sCanvas.createSprite(kScreenW, kBodyH);
    loadBest();
    drawMenu();
}

void loop() {
    uint32_t now = millis();
    if (now - sLastTickMs < 24) { delay(1); return; }
    sLastTickMs = now;

    KeyInput k = hal_poll_key();
    if (k.ch == 'm' || k.ch == 'M') hal_set_muted(!hal_status().audio_muted);

    if (sActiveGame < 0) {
        if (k.ch >= '1' && k.ch <= '6') {
            initGame(k.ch - '1');
        } else if (k.action == NavAction::ToggleDim || k.action == NavAction::Screenshot) {
            drawMenu();
        }
        return;
    }

    if (k.action == NavAction::Back) {
        saveBest(sActiveGame);
        sActiveGame = -1;
        drawMenu();
        return;
    }

    stepAndDrawGame(k);
}
