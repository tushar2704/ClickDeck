#include <Arduino.h>
#include <ClickDeckCore.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_random.h>

#include "omnidesk_logic.h"

using namespace clickdeck;
using namespace clickdeck::omnidesk;

namespace {

enum class DeskTab : uint8_t { Desk = 0, Notes, Qa, NetPin };

DeskTab sTab = DeskTab::Desk;
PinAuthManager sAuth;
WebServer sWeb(80);
bool sServerRunning = false;

char sQaQuery[64]{};
size_t sQaLen = 0;
QaMatch sBestQa{};
char sNoteBuf[512] = "# OmniDesk Note\nReady for sync.";
File sUploadFile;
bool sUploadOk = false;

const char kFallbackHtml[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>OmniDesk</title><style>body{background:#0b0f14;color:#e6edf3;font-family:system-ui;padding:16px}input,textarea,button{width:100%;margin:6px 0;padding:8px;background:#141b24;color:#e6edf3;border:1px solid #283648;border-radius:6px}button{background:#ffb000;color:#0b0f14;font-weight:700;border:none}</style></head><body><h2>OmniDesk OS</h2><input id="pin" placeholder="6-digit PIN"><button onclick="login()">Unlock</button><pre id="tel"></pre><textarea id="note" rows="5"></textarea><button onclick="saveNote()">Save Note</button><input id="q" placeholder="Search SD /kb/"><button onclick="ask()">Ask Q&A</button><pre id="qa"></pre><script>let tok="";async function login(){const r=await fetch("/api/login",{method:"POST",body:document.getElementById("pin").value});if(r.ok){tok=await r.text();loadTel();loadNote();}}async function loadTel(){const r=await fetch("/api/telemetry",{headers:{"X-Token":tok}});document.getElementById("tel").textContent=await r.text();}async function loadNote(){const r=await fetch("/api/note",{headers:{"X-Token":tok}});document.getElementById("note").value=await r.text();}async function saveNote(){await fetch("/api/note",{method:"POST",headers:{"X-Token":tok},body:document.getElementById("note").value});}async function ask(){const r=await fetch("/api/qa?q="+encodeURIComponent(document.getElementById("q").value),{headers:{"X-Token":tok}});document.getElementById("qa").textContent=await r.text();}</script></body></html>)HTML";

bool isAuthed() {
    String tok = sWeb.header("X-Token");
    if (tok.isEmpty() && sWeb.hasArg("token")) tok = sWeb.arg("token");
    return sAuth.validateToken(tok.c_str(), millis());
}

QaMatch runOfflineQa(const char* query) {
    QaMatch best{};
    char qTerms[kMaxQueryTerms][16]{};
    size_t qCount = tokenizeTerms(query, qTerms, kMaxQueryTerms);
    if (qCount == 0 || !hal_sd_mount()) return best;

    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) return best;
    if (!SD.exists("/kb")) return best;

    File dir = SD.open("/kb");
    char chunk[256];
    while (dir) {
        File f = dir.openNextFile();
        if (!f) break;
        if (!f.isDirectory()) {
            while (f.available()) {
                size_t n = f.readBytes(chunk, sizeof(chunk) - 1);
                chunk[n] = '\0';
                float sc = scoreChunkKeywords(qTerms, qCount, chunk);
                if (sc > best.score) {
                    best.score = sc;
                    strncpy(best.source, f.name(), sizeof(best.source) - 1);
                    strncpy(best.snippet, chunk, sizeof(best.snippet) - 1);
                }
            }
        }
        f.close();
    }
    if (dir) dir.close();
    return best;
}

void rotatePin() {
    uint32_t r = esp_random() % 1000000u;
    char p[8];
    snprintf(p, sizeof(p), "%06lu", static_cast<unsigned long>(r));
    sAuth.setPin(p);
    NvsStore nvs;
    if (nvs.begin("clk_od", false)) {
        nvs.putStr("pin", p);
        nvs.end();
    }
}

void setupRoutes() {
    sWeb.on("/api/login", HTTP_POST, []() {
        String body = sWeb.arg("plain");
        if (sAuth.verifyPin(body.c_str())) {
            sWeb.send(200, "text/plain", sAuth.issueToken(millis(), esp_random()));
        } else {
            sWeb.send(403, "text/plain", "Invalid PIN");
        }
    });

    sWeb.on("/api/telemetry", HTTP_GET, []() {
        if (!isAuthed()) { sWeb.send(401, "text/plain", "Auth required"); return; }
        char json[192];
        snprintf(json, sizeof(json),
                 "{\"heap\":%lu,\"max_blk\":%lu,\"cpu_mhz\":%u,\"batt\":%u,\"sd\":%s,\"uptime_s\":%lu}",
                 static_cast<unsigned long>(ESP.getFreeHeap()),
                 static_cast<unsigned long>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)),
                 getCpuFrequencyMhz(),
                 hal_update_battery(),
                 hal_status().sd_mounted ? "true" : "false",
                 static_cast<unsigned long>(millis() / 1000));
        sWeb.send(200, "application/json", json);
    });

    sWeb.on("/api/note", HTTP_GET, []() {
        if (!isAuthed()) { sWeb.send(401, "text/plain", "Auth required"); return; }
        sWeb.send(200, "text/markdown", sNoteBuf);
    });

    sWeb.on("/api/note", HTTP_POST, []() {
        if (!isAuthed()) { sWeb.send(401, "text/plain", "Auth required"); return; }
        String b = sWeb.arg("plain");
        strncpy(sNoteBuf, b.c_str(), sizeof(sNoteBuf) - 1);
        sNoteBuf[sizeof(sNoteBuf) - 1] = '\0';
        if (hal_sd_mount()) {
            ScopedSpiLock lock(kPinSdCs);
            if (lock.acquired()) {
                if (!SD.exists("/notes")) SD.mkdir("/notes");
                File f = SD.open("/notes/omnidesk.md", FILE_WRITE);
                if (f) { f.print(sNoteBuf); f.close(); }
            }
        }
        sWeb.send(200, "text/plain", "Saved");
    });

    sWeb.on("/api/qa", HTTP_GET, []() {
        if (!isAuthed()) { sWeb.send(401, "text/plain", "Auth required"); return; }
        QaMatch m = runOfflineQa(sWeb.arg("q").c_str());
        if (m.score <= 0.0f) { sWeb.send(200, "text/plain", "No match in /kb/"); return; }
        char out[192];
        snprintf(out, sizeof(out), "[%s | score=%.2f]\n%s", m.source, m.score, m.snippet);
        sWeb.send(200, "text/plain", out);
    });

    sWeb.on(
        "/api/upload", HTTP_POST,
        []() { sWeb.send(sUploadOk ? 200 : 400, "text/plain", sUploadOk ? "OK" : "ERR"); },
        []() {
            if (!isAuthed()) return;
            HTTPUpload& up = sWeb.upload();
            char dst[96];
            if (up.status == UPLOAD_FILE_START) {
                sUploadOk = false;
                if (!hal_sd_mount() || !safeJoinPath("/files", up.filename.c_str(), dst, sizeof(dst))) return;
                ScopedSpiLock lock(kPinSdCs);
                if (lock.acquired()) {
                    if (!SD.exists("/files")) SD.mkdir("/files");
                    sUploadFile = SD.open(dst, FILE_WRITE);
                }
            } else if (up.status == UPLOAD_FILE_WRITE && sUploadFile) {
                ScopedSpiLock lock(kPinSdCs);
                if (lock.acquired()) sUploadFile.write(up.buf, up.currentSize);
            } else if (up.status == UPLOAD_FILE_END && sUploadFile) {
                ScopedSpiLock lock(kPinSdCs);
                if (lock.acquired()) sUploadFile.close();
                sUploadOk = true;
            }
        });

    sWeb.onNotFound([]() {
        String uri = sWeb.uri();
        if (uri == "/") uri = "/index.html";
        char sdPath[96];
        if (hal_sd_mount() && safeJoinPath("/www", uri.c_str(), sdPath, sizeof(sdPath))) {
            ScopedSpiLock lock(kPinSdCs);
            if (lock.acquired() && SD.exists(sdPath)) {
                File f = SD.open(sdPath, FILE_READ);
                if (f && !f.isDirectory()) {
                    const char* mime = uri.endsWith(".js") ? "application/javascript" :
                                       uri.endsWith(".css") ? "text/css" : "text/html";
                    sWeb.streamFile(f, mime);
                    f.close();
                    return;
                }
                if (f) f.close();
            }
        }
        sWeb.send_P(200, "text/html", kFallbackHtml);
    });
}

void toggleServer() {
    if (sServerRunning) {
        sWeb.stop();
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_OFF);
        sServerRunning = false;
        hal_status().radio = RadioBadge::Off;
    } else {
        WiFi.mode(WIFI_AP);
        WiFi.softAP("ClickDeck-OmniDesk");
        setupRoutes();
        const char* hdrKeys[] = {"X-Token"};
        sWeb.collectHeaders(hdrKeys, 1);
        sWeb.begin();
        sServerRunning = true;
        hal_status().radio = RadioBadge::SoftAp;
    }
}

void drawUi() {
    const auto& th = kThemes[0];
    auto& d = M5Cardputer.Display;
    ui_draw_status_bar("OmniDesk", th);
    ui_clear_body(th);
    d.setTextSize(1);

    if (sTab == DeskTab::Desk) {
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(8, kBodyY + 8);
        d.print("OmniDesk Workstation");
        d.setTextColor(th.text, th.bg);
        d.setCursor(8, kBodyY + 26);
        d.printf("WebUI : %s", sServerRunning ? "192.168.4.1 (AP)" : "OFF ([W] Start)");
        d.setCursor(8, kBodyY + 42);
        d.printf("PIN   : %s ([R] Rotate)", sAuth.pin());
        d.setCursor(8, kBodyY + 58);
        d.printf("Heap  : %lu KB free", static_cast<unsigned long>(ESP.getFreeHeap() / 1024));
    } else if (sTab == DeskTab::Notes) {
        d.setTextColor(th.accent_cyan, th.bg);
        d.setCursor(8, kBodyY + 6);
        d.print("Synced Note (/notes/omnidesk.md):");
        d.setTextColor(th.text, th.bg);
        d.setTextWrap(true);
        d.setCursor(8, kBodyY + 22);
        d.print(sNoteBuf);
        d.setTextWrap(false);
    } else if (sTab == DeskTab::Qa) {
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(8, kBodyY + 6);
        d.printf("SD /kb/ Q&A: %s_", sQaQuery);
        d.setTextColor(th.text, th.bg);
        d.setTextWrap(true);
        d.setCursor(8, kBodyY + 24);
        d.print(sBestQa.score > 0.0f ? sBestQa.snippet : "Type query & press Enter");
        d.setTextWrap(false);
    } else if (sTab == DeskTab::NetPin) {
        d.setTextSize(2);
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(24, kBodyY + 28);
        d.printf("PIN: %s", sAuth.pin());
        d.setTextSize(1);
        d.setTextColor(th.muted, th.bg);
        d.setCursor(24, kBodyY + 58);
        d.print("SSID: ClickDeck-OmniDesk | [R] Rotate");
    }

    const KeyHint hints[] = {{"1-4", "Tab"}, {"W", "Web"}, {"R", "PIN"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 4, th);
}

}  // namespace

void setup() {
    hal_begin("OmniDesk");
    hal_sd_mount();
    NvsStore nvs;
    char savedPin[10]{};
    if (nvs.begin("clk_od", true) && nvs.getStr("pin", savedPin, sizeof(savedPin)) && strlen(savedPin) >= 4) {
        sAuth.setPin(savedPin);
        nvs.end();
    } else {
        rotatePin();
    }
    drawUi();
}

void loop() {
    if (sServerRunning) sWeb.handleClient();

    KeyInput k = hal_poll_key();
    if (k.action == NavAction::None) { delay(8); return; }
    if (k.action == NavAction::ToggleDim || k.action == NavAction::Screenshot) { drawUi(); return; }

    if (sTab == DeskTab::Qa && k.action == NavAction::Char && sQaLen + 1 < sizeof(sQaQuery)) {
        sQaQuery[sQaLen++] = k.ch;
        sQaQuery[sQaLen] = '\0';
        drawUi();
        return;
    }
    if (sTab == DeskTab::Qa && k.action == NavAction::Backspace && sQaLen > 0) {
        sQaQuery[--sQaLen] = '\0';
        drawUi();
        return;
    }
    if (sTab == DeskTab::Qa && k.action == NavAction::Enter) {
        sBestQa = runOfflineQa(sQaQuery);
        drawUi();
        return;
    }

    if (k.ch >= '1' && k.ch <= '4') sTab = static_cast<DeskTab>(k.ch - '1');
    else if (k.ch == 'w' || k.ch == 'W') toggleServer();
    else if (k.ch == 'r' || k.ch == 'R') rotatePin();
    drawUi();
}
