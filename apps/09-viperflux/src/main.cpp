#include <Arduino.h>
#include <ClickDeckCore.h>
#include <WiFi.h>
#include <esp_now.h>

#include "viperflux_engine.h"

using namespace clickdeck;
using namespace clickdeck::viperflux;

namespace {

M5Canvas sCanvas(&M5Cardputer.Display);
SnakeEngine sSnake;
uint16_t sBest[3]{};
bool sEspNowOn = false;
uint16_t sSeq = 0;
uint16_t sPeerScore = 0;
int8_t sPeerX = -1, sPeerY = -1;
bool sPeerAlive = false;
uint32_t sLastStepMs = 0;
const uint8_t kBroadcastMac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void onEspNowRecv(const uint8_t*, const uint8_t* data, int len) {
    if (len != sizeof(EspNowPacket)) return;
    EspNowPacket pkt;
    memcpy(&pkt, data, sizeof(pkt));
    if (pkt.magic != 0x56465831u) return;
    if (pkt.crc8 != calcCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1)) return;
    sPeerScore = pkt.score;
    sPeerX = pkt.headX;
    sPeerY = pkt.headY;
    sPeerAlive = pkt.alive != 0;
}

void toggleEspNow() {
    if (sEspNowOn) {
        esp_now_deinit();
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        sEspNowOn = false;
        hal_status().radio = RadioBadge::Off;
    } else {
        WiFi.mode(WIFI_STA);
        if (esp_now_init() == ESP_OK) {
            esp_now_register_recv_cb(onEspNowRecv);
            esp_now_peer_info_t peer{};
            memcpy(peer.peer_addr, kBroadcastMac, 6);
            peer.channel = 0;
            peer.encrypt = false;
            esp_now_add_peer(&peer);
            sEspNowOn = true;
            hal_status().radio = RadioBadge::EspNow;
        }
    }
}

void saveBest() {
    uint8_t idx = static_cast<uint8_t>(sSnake.mode);
    if (sSnake.score > sBest[idx]) {
        sBest[idx] = sSnake.score;
        NvsStore nvs;
        if (nvs.begin("clk_vf", false)) {
            nvs.putBytes("best3", sBest, sizeof(sBest));
            nvs.end();
        }
    }
}

void drawArena() {
    const auto& th = kThemes[0];
    const char* mNames[] = {"Classic", "Portal", "Tilt"};
    char title[26];
    snprintf(title, sizeof(title), "VF:%s %u", mNames[static_cast<int>(sSnake.mode)], sSnake.score);
    ui_draw_status_bar(title, th);

    sCanvas.fillSprite(th.bg);
    if (sSnake.mode == Mode::Portal) {
        sCanvas.fillCircle(sSnake.portalA.x * 8 + 4, sSnake.portalA.y * 8 + 4, 4, th.accent_cyan);
        sCanvas.fillCircle(sSnake.portalB.x * 8 + 4, sSnake.portalB.y * 8 + 4, 4, th.accent_amber);
    }
    sCanvas.fillRect(sSnake.food.x * 8 + 1, sSnake.food.y * 8 + 1, 6, 6, th.err);

    for (int i = 0; i < sSnake.len; ++i) {
        sCanvas.fillRect(sSnake.body[i].x * 8 + 1, sSnake.body[i].y * 8 + 1, 6, 6, i == 0 ? th.accent_amber : th.ok);
    }
    if (sEspNowOn && sPeerAlive && sPeerX >= 0) {
        sCanvas.drawRect(sPeerX * 8, sPeerY * 8, 8, 8, th.accent_cyan);
    }
    if (!sSnake.alive) {
        sCanvas.fillRect(48, 34, 144, 34, th.surface);
        sCanvas.drawRect(48, 34, 144, 34, th.err);
        sCanvas.setTextColor(th.err);
        sCanvas.setCursor(74, 42);
        sCanvas.print("GAME OVER [Ent]");
    }
    sCanvas.pushSprite(0, kBodyY);
}

}  // namespace

void setup() {
    hal_begin("ViperFlux");
    sCanvas.setColorDepth(8);
    sCanvas.createSprite(kScreenW, kBodyH);
    NvsStore nvs;
    if (nvs.begin("clk_vf", true)) { nvs.getBytes("best3", sBest, sizeof(sBest)); nvs.end(); }
    sSnake.reset(Mode::Classic);
    const KeyHint hints[] = {{"WASD", "Move"}, {"1-3", "Mode"}, {"E", "ESP-NOW"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 4, kThemes[0]);
}

void loop() {
    KeyInput k = hal_poll_key();
    if (k.ch == '1') sSnake.reset(Mode::Classic);
    else if (k.ch == '2') sSnake.reset(Mode::Portal);
    else if (k.ch == '3') sSnake.reset(Mode::GravityTilt);
    else if (k.ch == 'e' || k.ch == 'E') toggleEspNow();
    else if (!sSnake.alive && k.action == NavAction::Enter) sSnake.reset(sSnake.mode);
    else if (k.ch == 'w' || k.action == NavAction::Up) sSnake.setDir(Dir::Up);
    else if (k.ch == 's' || k.action == NavAction::Down) sSnake.setDir(Dir::Down);
    else if (k.ch == 'a' || k.action == NavAction::Left) sSnake.setDir(Dir::Left);
    else if (k.ch == 'd' || k.action == NavAction::Right) sSnake.setDir(Dir::Right);

    if (sSnake.mode == Mode::GravityTilt) {
        float ax = 0, ay = 0, az = 0;
        if (hal_imu_accel(ax, ay, az)) {
            if (ax > 0.35f) sSnake.setDir(Dir::Right);
            else if (ax < -0.35f) sSnake.setDir(Dir::Left);
            else if (ay > 0.35f) sSnake.setDir(Dir::Down);
            else if (ay < -0.35f) sSnake.setDir(Dir::Up);
        }
    }

    uint32_t now = millis();
    if (now - sLastStepMs >= 130) {
        sLastStepMs = now;
        if (sSnake.alive) {
            if (sSnake.step()) hal_audio_tone(987, 30);
            if (!sSnake.alive) { saveBest(); hal_audio_tone(180, 160); }
        }
        if (sEspNowOn) {
            EspNowPacket pkt{0x56465831u, ++sSeq, sSnake.score, sSnake.body[0].x, sSnake.body[0].y, static_cast<uint8_t>(sSnake.alive), 0};
            pkt.crc8 = calcCrc8(reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt) - 1);
            esp_now_send(kBroadcastMac, reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt));
        }
        drawArena();
    }
    delay(6);
}
