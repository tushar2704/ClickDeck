#include <Arduino.h>
#include <ClickDeckCore.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <qrcode.h>

#include "partybox_html.h"
#include "partybox_logic.h"

using namespace clickdeck;
using namespace clickdeck::partybox;

namespace {

constexpr const char* kPartySsid = "ClickDeck-Party";
DNSServer sDns;
WebServer sWeb(80);
PartyLobby sLobby;
bool sShowQr = true;

TriviaItem sTrivia[12] = {
    {"Cardputer-Adv MCU?", "ESP32-S3", "RP2040", "ATmega328", 0},
    {"Cardputer-Adv Keyboard IC?", "TCA8418", "74HC138", "PCF8574", 0},
    {"Cardputer-Adv Audio Codec?", "ES8311", "PCM5102", "WM8960", 0},
    {"Cardputer-Adv IMU?", "BMI270", "MPU6050", "BNO055", 0},
};
size_t sTriviaCount = 4;

void loadSdTrivia() {
    if (!hal_sd_mount()) return;
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired() || !SD.exists("/partybox/trivia.txt")) return;
    File f = SD.open("/partybox/trivia.txt", FILE_READ);
    while (f && f.available() && sTriviaCount < 12) {
        // Format: Question|A|B|C|idx
        String line = f.readStringUntil('\n');
        line.trim();
        int p1 = line.indexOf('|'), p2 = line.indexOf('|', p1 + 1), p3 = line.indexOf('|', p2 + 1), p4 = line.indexOf('|', p3 + 1);
        if (p1 > 0 && p2 > p1 && p3 > p2 && p4 > p3) {
            auto& t = sTrivia[sTriviaCount++];
            strncpy(t.q, line.substring(0, p1).c_str(), sizeof(t.q) - 1);
            strncpy(t.a, line.substring(p1 + 1, p2).c_str(), sizeof(t.a) - 1);
            strncpy(t.b, line.substring(p2 + 1, p3).c_str(), sizeof(t.b) - 1);
            strncpy(t.c, line.substring(p3 + 1, p4).c_str(), sizeof(t.c) - 1);
            t.correctIdx = static_cast<uint8_t>(line.substring(p4 + 1).toInt() % 3);
        }
    }
    if (f) f.close();
}

void drawQr(int16_t ox, int16_t oy, const char* text) {
    QRCode qr;
    uint8_t buf[qrcode_getBufferSize(3)];
    qrcode_initText(&qr, buf, 3, ECC_LOW, text);
    int16_t sc = 2;
    M5Cardputer.Display.fillRect(ox - 2, oy - 2, qr.size * sc + 4, qr.size * sc + 4, TFT_WHITE);
    for (uint8_t y = 0; y < qr.size; ++y)
        for (uint8_t x = 0; x < qr.size; ++x)
            if (qrcode_getModule(&qr, x, y))
                M5Cardputer.Display.fillRect(ox + x * sc, oy + y * sc, sc, sc, TFT_BLACK);
}

void drawHostUi() {
    const auto& th = kThemes[0];
    char title[28];
    snprintf(title, sizeof(title), "PartyBox P:%u", static_cast<unsigned>(sLobby.activeCount()));
    ui_draw_status_bar(title, th);
    ui_clear_body(th);
    auto& d = M5Cardputer.Display;
    d.setTextSize(1);

    if (sShowQr) {
        drawQr(8, kBodyY + 8, "http://192.168.4.1");
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(78, kBodyY + 10);
        d.printf("SSID: %s", kPartySsid);
        d.setTextColor(th.accent_cyan, th.bg);
        d.setCursor(78, kBodyY + 24);
        d.print("URL : 192.168.4.1");
        d.setTextColor(th.text, th.bg);
        d.setCursor(78, kBodyY + 40);
        d.printf("Game: %s", kGameNames[sLobby.activeGame]);
        d.setTextColor(th.muted, th.bg);
        d.setCursor(78, kBodyY + 56);
        d.printf("12 Browser Games Ready");
    } else {
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(8, kBodyY + 6);
        d.printf("Scoreboard (%s):", kGameNames[sLobby.activeGame]);
        int row = 0;
        for (size_t i = 0; i < kMaxPlayers && row < 6; ++i) {
            if (!sLobby.players[i].active) continue;
            d.setTextColor(th.text, th.bg);
            d.setCursor(10, kBodyY + 22 + row * 12);
            d.printf("%-16s %ld pts", sLobby.players[i].name, static_cast<long>(sLobby.players[i].score));
            ++row;
        }
    }

    const KeyHint hints[] = {{"L/R", "Game"}, {"Q", "QR/Board"}, {"Ent", "Chime"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 4, th);
}

void setupWeb() {
    sWeb.on("/", HTTP_GET, []() {
        sWeb.sendHeader("Content-Encoding", "gzip");
        sWeb.send_P(200, "text/html", reinterpret_cast<const char*>(kPartyBoxHtmlGz), kPartyBoxHtmlGzLen);
    });
    sWeb.on("/api/join", HTTP_POST, []() {
        sLobby.joinPlayer(sWeb.arg("name").c_str(), millis());
        hal_audio_tone(1046, 40);
        sWeb.send(200, "text/plain", "OK");
        drawHostUi();
    });
    sWeb.on("/api/score", HTTP_POST, []() {
        int32_t delta = sWeb.arg("d").toInt();
        sLobby.addScore(sWeb.arg("name").c_str(), delta, millis());
        hal_audio_tone(delta > 0 ? 1318 : 220, 35);
        sWeb.send(200, "text/plain", "OK");
        drawHostUi();
    });
    sWeb.on("/api/state", HTTP_GET, []() {
        String j = "{\"players\":[";
        bool first = true;
        for (const auto& p : sLobby.players) {
            if (!p.active) continue;
            if (!first) j += ",";
            first = false;
            j += "{\"name\":\"" + String(p.name) + "\",\"score\":" + String(p.score) + "}";
        }
        j += "],\"trivia\":[";
        for (size_t i = 0; i < sTriviaCount; ++i) {
            if (i > 0) j += ",";
            j += "{\"q\":\"" + String(sTrivia[i].q) + "\",\"a\":\"" + String(sTrivia[i].a) +
                 "\",\"b\":\"" + String(sTrivia[i].b) + "\",\"c\":\"" + String(sTrivia[i].c) +
                 "\",\"ok\":" + String(sTrivia[i].correctIdx) + "}";
        }
        j += "]}";
        sWeb.send(200, "application/json", j);
    });
    sWeb.onNotFound([]() {
        sWeb.sendHeader("Location", "http://192.168.4.1/", true);
        sWeb.send(302, "text/plain", "");
    });
    sWeb.begin();
}

}  // namespace

void setup() {
    hal_begin("PartyBox AP");
    loadSdTrivia();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(kPartySsid);
    sDns.start(53, "*", WiFi.softAPIP());
    hal_status().radio = RadioBadge::SoftAp;
    setupWeb();
    drawHostUi();
}

void loop() {
    sDns.processNextRequest();
    sWeb.handleClient();

    KeyInput k = hal_poll_key();
    if (k.action == NavAction::None) { delay(6); return; }
    if (k.ch == 'q' || k.ch == 'Q') sShowQr = !sShowQr;
    else if (k.action == NavAction::Right || k.ch == 'd') sLobby.activeGame = (sLobby.activeGame + 1) % kGameCount;
    else if (k.action == NavAction::Left || k.ch == 'a') sLobby.activeGame = (sLobby.activeGame + kGameCount - 1) % kGameCount;
    else if (k.action == NavAction::Enter) hal_audio_tone(880, 70);
    drawHostUi();
}
