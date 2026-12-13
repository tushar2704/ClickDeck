#include <Arduino.h>
#include <ClickDeckCore.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <mbedtls/sha256.h>
#include <qrcode.h>

#include "boothub_logic.h"
#include "webui_html.h"

using namespace clickdeck;
using namespace clickdeck::boothub;

namespace {

enum class ViewState : uint8_t {
    SdList = 0,
    WebUiAp,
    OtaCatalog,
    ChargeMode,
    WifiProvision,
};

struct SdAppEntry {
    char name[48];
    uint32_t size;
};

constexpr size_t kMaxSdApps = 64;
constexpr uint32_t kOta0MaxBytes = 0x320000;  // 3.2 MB ota_0 slot in partitions_boothub_8MB.csv
constexpr const char* kApSsid = "ClickDeck-BootHub";

SdAppEntry sSdApps[kMaxSdApps];
size_t sSdCount = 0;
int sSdSel = 0;

OtaCatalogEntry sOtaApps[kMaxCatalogApps];
size_t sOtaCount = 0;
int sOtaSel = 0;

ViewState sState = ViewState::SdList;
WebServer sWeb(80);
bool sApRunning = false;

// Uploader streaming state
File sUploadFile;
esp_ota_handle_t sUploadOta = 0;
const esp_partition_t* sOtaPart = nullptr;
bool sUploadToOta = false;
bool sUploadOk = false;
uint32_t sUploadBytes = 0;
uint8_t sUploadHdr[24]{};
size_t sUploadHdrLen = 0;

// NVS-provisioned STA / Catalog URL (never hardcoded in repo)
char sStaSsid[33]{};
char sStaPass[65]{};
char sCatalogUrl[128]{};
char sApPass[33]{};

// Wi-Fi setup input state
uint8_t sSetupField = 0;  // 0=SSID, 1=PASS, 2=CatalogURL
char sSetupBuf[128]{};
size_t sSetupLen = 0;

uint32_t sLastBattTick = 0;
char sStatusMsg[64] = "Ready";

void loadNvsConfig() {
    NvsStore nvs;
    if (nvs.begin("clk_bh", true)) {
        nvs.getStr("ssid", sStaSsid, sizeof(sStaSsid), "");
        nvs.getStr("pass", sStaPass, sizeof(sStaPass), "");
        nvs.getStr("cat_url", sCatalogUrl, sizeof(sCatalogUrl), "");
        nvs.getStr("ap_pass", sApPass, sizeof(sApPass), "clickdeck");
        nvs.end();
    }
}

void saveNvsConfig() {
    NvsStore nvs;
    if (nvs.begin("clk_bh", false)) {
        nvs.putStr("ssid", sStaSsid);
        nvs.putStr("pass", sStaPass);
        nvs.putStr("cat_url", sCatalogUrl);
        nvs.putStr("ap_pass", sApPass);
        nvs.end();
    }
}

void stopRadios() {
    if (sApRunning) {
        sWeb.stop();
        sApRunning = false;
    }
    WiFi.softAPdisconnect(true);
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
    hal_status().radio = RadioBadge::Off;
}

void scanSdApps() {
    sSdCount = 0;
    sSdSel = 0;
    if (!hal_sd_mount()) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "No microSD detected");
        return;
    }
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "SPI busy");
        return;
    }
    if (!SD.exists("/apps")) {
        SD.mkdir("/apps");
    }
    File dir = SD.open("/apps");
    if (!dir || !dir.isDirectory()) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Cannot open /apps");
        return;
    }
    while (sSdCount < kMaxSdApps) {
        File f = dir.openNextFile();
        if (!f) break;
        if (!f.isDirectory()) {
            const char* fname = f.name();
            const char* base = fname;
            for (const char* p = fname; *p; ++p) {
                if (*p == '/' || *p == '\\') base = p + 1;
            }
            size_t len = strlen(base);
            if (len > 4 && strcasecmp(base + len - 4, ".bin") == 0) {
                strncpy(sSdApps[sSdCount].name, base, sizeof(sSdApps[0].name) - 1);
                sSdApps[sSdCount].name[sizeof(sSdApps[0].name) - 1] = '\0';
                sSdApps[sSdCount].size = static_cast<uint32_t>(f.size());
                ++sSdCount;
            }
        }
        f.close();
    }
    dir.close();
    snprintf(sStatusMsg, sizeof(sStatusMsg), "%u apps in /apps", static_cast<unsigned>(sSdCount));
}

bool flashSdAppAndBoot(const char* filename) {
    char fullPath[64];
    if (!sanitizeSdAppPath(filename, fullPath, sizeof(fullPath))) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Invalid filename");
        return false;
    }

    const esp_partition_t* ota0 = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
    if (!ota0) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "No ota_0 partition");
        return false;
    }

    uint8_t buf[4096];
    uint32_t totalSize = 0;
    uint32_t written = 0;
    esp_ota_handle_t otaHandle = 0;

    {
        ScopedSpiLock lock(kPinSdCs);
        if (!lock.acquired()) return false;
        File f = SD.open(fullPath, FILE_READ);
        if (!f) {
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Open failed");
            return false;
        }
        totalSize = static_cast<uint32_t>(f.size());
        size_t hdrRead = f.read(buf, 24);
        auto chk = validateEsp32S3ImageHeader(buf, hdrRead, totalSize, ota0->size);
        if (!chk.valid) {
            f.close();
            snprintf(sStatusMsg, sizeof(sStatusMsg), "%s", chk.error ? chk.error : "Bad bin");
            hal_audio_tone(220, 120);
            return false;
        }
        f.seek(0);

        if (esp_ota_begin(ota0, totalSize, &otaHandle) != ESP_OK) {
            f.close();
            snprintf(sStatusMsg, sizeof(sStatusMsg), "esp_ota_begin fail");
            return false;
        }

        while (written < totalSize) {
            size_t r = f.read(buf, sizeof(buf));
            if (r == 0) break;
            if (esp_ota_write(otaHandle, buf, r) != ESP_OK) {
                esp_ota_abort(otaHandle);
                f.close();
                snprintf(sStatusMsg, sizeof(sStatusMsg), "OTA write failed");
                return false;
            }
            written += static_cast<uint32_t>(r);
            uint8_t pct = static_cast<uint8_t>((written * 100ULL) / totalSize);
            ui_draw_progress(12, 62, 216, 18, pct, "Flashing ota_0...", kThemes[0]);
        }
        f.close();
    }

    if (written != totalSize || esp_ota_end(otaHandle) != ESP_OK) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "OTA verify failed");
        hal_audio_tone(220, 150);
        return false;
    }

    if (esp_ota_set_boot_partition(ota0) != ESP_OK) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Set boot fail");
        return false;
    }

    hal_audio_tone(880, 70);
    delay(80);
    hal_audio_tone(1320, 90);
    delay(120);
    esp_restart();
    return true;
}

void drawScreen();

void setupWebRoutes() {
    sWeb.on("/", HTTP_GET, []() {
        sWeb.sendHeader("Content-Encoding", "gzip");
        sWeb.send_P(200, "text/html", reinterpret_cast<const char*>(kWebUiHtmlGz), kWebUiHtmlGzLen);
    });

    sWeb.on("/api/apps", HTTP_GET, []() {
        String json = "{\"apps\":[";
        for (size_t i = 0; i < sSdCount; ++i) {
            if (i > 0) json += ",";
            json += "{\"name\":\"";
            json += sSdApps[i].name;
            json += "\",\"size\":";
            json += String(sSdApps[i].size);
            json += "}";
        }
        json += "]}";
        sWeb.send(200, "application/json", json);
    });

    sWeb.on("/api/boot", HTTP_POST, []() {
        String name = sWeb.arg("name");
        sWeb.send(200, "text/plain", "Flashing " + name + "...");
        delay(100);
        stopRadios();
        if (!flashSdAppAndBoot(name.c_str())) {
            sState = ViewState::SdList;
            drawScreen();
        }
    });

    sWeb.on(
        "/upload", HTTP_POST,
        []() {
            sWeb.send(sUploadOk ? 200 : 400, "text/plain", sUploadOk ? "Upload complete!" : "Upload rejected/failed");
            scanSdApps();
            if (sUploadOk && sUploadToOta && sOtaPart) {
                if (esp_ota_set_boot_partition(sOtaPart) == ESP_OK) {
                    delay(150);
                    esp_restart();
                }
            }
            drawScreen();
        },
        []() {
            HTTPUpload& up = sWeb.upload();
            if (up.status == UPLOAD_FILE_START) {
                sUploadOk = false;
                sUploadBytes = 0;
                sUploadHdrLen = 0;
                sUploadToOta = (sWeb.arg("mode") == "ota");
                sOtaPart = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
                char targetPath[64];
                if (!hal_sd_mount() || !sanitizeSdAppPath(up.filename.c_str(), targetPath, sizeof(targetPath))) {
                    return;
                }
                ScopedSpiLock lock(kPinSdCs);
                if (lock.acquired()) {
                    if (!SD.exists("/apps")) SD.mkdir("/apps");
                    sUploadFile = SD.open(targetPath, FILE_WRITE);
                }
                if (sUploadToOta && sOtaPart) {
                    if (esp_ota_begin(sOtaPart, OTA_SIZE_UNKNOWN, &sUploadOta) != ESP_OK) {
                        sUploadToOta = false;
                    }
                }
            } else if (up.status == UPLOAD_FILE_WRITE) {
                if (sUploadFile) {
                    if (sUploadHdrLen < 24) {
                        size_t need = 24 - sUploadHdrLen;
                        size_t take = up.currentSize < need ? up.currentSize : need;
                        memcpy(sUploadHdr + sUploadHdrLen, up.buf, take);
                        sUploadHdrLen += take;
                    }
                    ScopedSpiLock lock(kPinSdCs);
                    if (lock.acquired()) {
                        sUploadFile.write(up.buf, up.currentSize);
                    }
                    if (sUploadToOta) {
                        if (esp_ota_write(sUploadOta, up.buf, up.currentSize) != ESP_OK) {
                            esp_ota_abort(sUploadOta);
                            sUploadToOta = false;
                        }
                    }
                    sUploadBytes += up.currentSize;
                }
            } else if (up.status == UPLOAD_FILE_END) {
                if (sUploadFile) {
                    ScopedSpiLock lock(kPinSdCs);
                    if (lock.acquired()) sUploadFile.close();
                }
                auto chk = validateEsp32S3ImageHeader(sUploadHdr, sUploadHdrLen, sUploadBytes, kOta0MaxBytes);
                sUploadOk = chk.valid;
                if (sUploadToOta) {
                    if (sUploadOk && esp_ota_end(sUploadOta) == ESP_OK) {
                        // Ready to set boot partition in completion handler
                    } else {
                        esp_ota_abort(sUploadOta);
                        sUploadToOta = false;
                    }
                }
            }
        });
}

void startSoftApWebUi() {
    stopRadios();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(kApSsid, strlen(sApPass) >= 8 ? sApPass : nullptr);
    setupWebRoutes();
    sWeb.begin();
    sApRunning = true;
    hal_status().radio = RadioBadge::SoftAp;
    sState = ViewState::WebUiAp;
    snprintf(sStatusMsg, sizeof(sStatusMsg), "AP %s @ 192.168.4.1", kApSsid);
}

bool connectStaAndFetchCatalog() {
    if (strlen(sStaSsid) == 0 || strlen(sCatalogUrl) == 0) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Set WiFi & URL via [W]");
        return false;
    }
    stopRadios();
    WiFi.mode(WIFI_STA);
    hal_status().radio = RadioBadge::StaConnecting;
    drawScreen();

    WiFi.begin(sStaSsid, sStaPass);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) {
        delay(200);
    }
    if (WiFi.status() != WL_CONNECTED) {
        stopRadios();
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Wi-Fi connect timeout");
        return false;
    }
    hal_status().radio = RadioBadge::StaConnected;

    HTTPClient http;
    http.begin(sCatalogUrl);
    int code = http.GET();
    if (code != 200) {
        http.end();
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Catalog HTTP %d", code);
        return false;
    }
    String payload = http.getString();
    http.end();

    sOtaCount = parseOtaCatalogJson(payload.c_str(), payload.length(), sOtaApps, kMaxCatalogApps);
    sOtaSel = 0;
    snprintf(sStatusMsg, sizeof(sStatusMsg), "Loaded %u OTA apps", static_cast<unsigned>(sOtaCount));
    return true;
}

bool downloadOtaAndSave(const OtaCatalogEntry& entry) {
    if (!hal_sd_mount()) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "SD required for OTA");
        return false;
    }
    char targetPath[64];
    if (!sanitizeSdAppPath(entry.name, targetPath, sizeof(targetPath))) return false;

    HTTPClient http;
    http.begin(entry.url);
    int code = http.GET();
    if (code != 200) {
        http.end();
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Download HTTP %d", code);
        return false;
    }

    int contentLen = http.getSize();
    WiFiClient* stream = http.getStreamPtr();
    uint8_t buf[4096];
    uint8_t sha[32]{};

    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    mbedtls_sha256_starts(&ctx, 0);

    File out;
    {
        ScopedSpiLock lock(kPinSdCs);
        if (!lock.acquired()) {
            http.end();
            mbedtls_sha256_free(&ctx);
            return false;
        }
        if (!SD.exists("/apps")) SD.mkdir("/apps");
        out = SD.open(targetPath, FILE_WRITE);
    }
    if (!out) {
        http.end();
        mbedtls_sha256_free(&ctx);
        return false;
    }

    uint32_t total = 0;
    while (http.connected() && (contentLen < 0 || static_cast<int>(total) < contentLen)) {
        size_t avail = stream->available();
        if (avail > 0) {
            size_t toRead = avail > sizeof(buf) ? sizeof(buf) : avail;
            int n = stream->readBytes(buf, toRead);
            if (n > 0) {
                mbedtls_sha256_update(&ctx, buf, n);
                ScopedSpiLock lock(kPinSdCs);
                if (lock.acquired()) out.write(buf, n);
                total += static_cast<uint32_t>(n);
                if (contentLen > 0) {
                    uint8_t pct = static_cast<uint8_t>((total * 100ULL) / static_cast<uint32_t>(contentLen));
                    ui_draw_progress(12, 62, 216, 18, pct, "Verifying OTA...", kThemes[0]);
                }
            }
        } else {
            delay(2);
        }
    }
    {
        ScopedSpiLock lock(kPinSdCs);
        if (lock.acquired()) out.close();
    }
    http.end();
    mbedtls_sha256_finish(&ctx, sha);
    mbedtls_sha256_free(&ctx);

    if (!hexDigestEqual(sha, entry.sha256)) {
        ScopedSpiLock lock(kPinSdCs);
        if (lock.acquired()) SD.remove(targetPath);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "SHA-256 mismatch!");
        hal_audio_tone(200, 180);
        return false;
    }

    hal_audio_tone(1046, 80);
    scanSdApps();
    sState = ViewState::SdList;
    snprintf(sStatusMsg, sizeof(sStatusMsg), "Verified %s", entry.name);
    return true;
}

void drawQrCode(int16_t ox, int16_t oy, const char* text) {
    QRCode qr;
    uint8_t qrBytes[qrcode_getBufferSize(3)];
    qrcode_initText(&qr, qrBytes, 3, ECC_LOW, text);
    int16_t scale = 2;
    int16_t box = qr.size * scale + 4;
    M5Cardputer.Display.fillRect(ox - 2, oy - 2, box, box, TFT_WHITE);
    for (uint8_t y = 0; y < qr.size; ++y) {
        for (uint8_t x = 0; x < qr.size; ++x) {
            if (qrcode_getModule(&qr, x, y)) {
                M5Cardputer.Display.fillRect(ox + x * scale, oy + y * scale, scale, scale, TFT_BLACK);
            }
        }
    }
}

void drawScreen() {
    const auto& th = kThemes[0];
    auto& d = M5Cardputer.Display;

    if (sState == ViewState::ChargeMode) {
        d.fillScreen(th.bg);
        d.setTextSize(2);
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(22, 32);
        d.printf("CHARGE %u%%", hal_status().battery_pct);
        d.setTextSize(1);
        d.setTextColor(th.muted, th.bg);
        d.setCursor(22, 62);
        d.print("80 MHz | Radios OFF | 5% BL");
        d.setCursor(22, 80);
        d.print("Press any key to wake BootHub");
        return;
    }

    ui_draw_status_bar("BootHub", th);
    ui_clear_body(th);
    d.setTextSize(1);

    if (sState == ViewState::SdList) {
        if (sSdCount == 0) {
            d.setTextColor(th.muted, th.bg);
            d.setCursor(12, 34);
            d.print("No /apps/*.bin found on microSD.");
            d.setCursor(12, 50);
            d.print("Press [U] for Phone WebUI Upload");
            d.setCursor(12, 64);
            d.print("or [O] for JSON OTA Catalog.");
        } else {
            const int maxRows = 5;
            int start = (sSdSel >= maxRows) ? (sSdSel - maxRows + 1) : 0;
            for (int i = 0; i < maxRows && (start + i) < static_cast<int>(sSdCount); ++i) {
                int idx = start + i;
                int16_t ry = kBodyY + 4 + i * 16;
                bool sel = (idx == sSdSel);
                if (sel) {
                    d.fillRect(4, ry - 1, kScreenW - 8, 14, th.surface_alt);
                }
                d.setTextColor(sel ? th.accent_amber : th.text, sel ? th.surface_alt : th.bg);
                d.setCursor(8, ry + 2);
                d.printf("%c %-22.22s %4luKB", sel ? '>' : ' ', sSdApps[idx].name,
                         static_cast<unsigned long>(sSdApps[idx].size / 1024));
            }
        }
        d.setTextColor(th.accent_cyan, th.bg);
        d.setCursor(8, kBodyY + kBodyH - 12);
        d.print(sStatusMsg);

        const KeyHint hints[] = {{"Ent", "Boot"}, {"U", "Web"}, {"O", "OTA"}, {"C", "Chg"}, {"W", "Net"}};
        ui_draw_hint_bar(hints, 5, th);
    } else if (sState == ViewState::WebUiAp) {
        drawQrCode(10, kBodyY + 10, "http://192.168.4.1");
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(84, kBodyY + 12);
        d.print("SoftAP Active");
        d.setTextColor(th.text, th.bg);
        d.setCursor(84, kBodyY + 26);
        d.printf("SSID: %s", kApSsid);
        d.setCursor(84, kBodyY + 40);
        d.print("URL : 192.168.4.1");
        d.setTextColor(th.muted, th.bg);
        d.setCursor(84, kBodyY + 56);
        d.print("Upload .bin via phone");
        d.setCursor(84, kBodyY + 68);
        d.print("to SD /apps/ or ota_0");

        const KeyHint hints[] = {{"Esc", "Stop AP"}, {"Fn+C", "Dim"}};
        ui_draw_hint_bar(hints, 2, th);
    } else if (sState == ViewState::OtaCatalog) {
        if (sOtaCount == 0) {
            d.setTextColor(th.muted, th.bg);
            d.setCursor(10, 42);
            d.print(sStatusMsg);
        } else {
            const int maxRows = 5;
            int start = (sOtaSel >= maxRows) ? (sOtaSel - maxRows + 1) : 0;
            for (int i = 0; i < maxRows && (start + i) < static_cast<int>(sOtaCount); ++i) {
                int idx = start + i;
                int16_t ry = kBodyY + 4 + i * 16;
                bool sel = (idx == sOtaSel);
                if (sel) d.fillRect(4, ry - 1, kScreenW - 8, 14, th.surface_alt);
                d.setTextColor(sel ? th.accent_amber : th.text, sel ? th.surface_alt : th.bg);
                d.setCursor(8, ry + 2);
                d.printf("%c %-18.18s v%-7.7s %3luK", sel ? '>' : ' ', sOtaApps[idx].name,
                         sOtaApps[idx].version, static_cast<unsigned long>(sOtaApps[idx].size / 1024));
            }
        }
        d.setTextColor(th.accent_cyan, th.bg);
        d.setCursor(8, kBodyY + kBodyH - 12);
        d.print(sStatusMsg);
        const KeyHint hints[] = {{"Ent", "Verify+DL"}, {"Esc", "Back"}};
        ui_draw_hint_bar(hints, 2, th);
    } else if (sState == ViewState::WifiProvision) {
        const char* titles[] = {"Wi-Fi SSID:", "Wi-Fi Pass:", "OTA JSON URL:"};
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(8, kBodyY + 10);
        d.print("NVS Provisioning (No secrets in code)");
        d.setTextColor(th.accent_cyan, th.bg);
        d.setCursor(8, kBodyY + 28);
        d.print(titles[sSetupField]);
        d.fillRect(8, kBodyY + 42, kScreenW - 16, 18, th.surface);
        d.drawRect(8, kBodyY + 42, kScreenW - 16, 18, th.border);
        d.setTextColor(th.text, th.surface);
        d.setCursor(12, kBodyY + 47);
        if (sSetupField == 1) {
            for (size_t i = 0; i < sSetupLen && i < 32; ++i) d.print('*');
        } else {
            d.printf("%.34s", sSetupBuf);
        }
        const KeyHint hints[] = {{"Ent", "Save/Next"}, {"Esc", "Cancel"}};
        ui_draw_hint_bar(hints, 2, th);
    }
}

void enterSetupField(uint8_t field) {
    sSetupField = field;
    const char* src = (field == 0) ? sStaSsid : (field == 1 ? sStaPass : sCatalogUrl);
    strncpy(sSetupBuf, src, sizeof(sSetupBuf) - 1);
    sSetupBuf[sizeof(sSetupBuf) - 1] = '\0';
    sSetupLen = strlen(sSetupBuf);
    sState = ViewState::WifiProvision;
}

}  // namespace

void setup() {
    hal_begin("BootHub");
    loadNvsConfig();
    scanSdApps();
    drawScreen();
}

void loop() {
    if (sApRunning) {
        sWeb.handleClient();
    }

    if (millis() - sLastBattTick > 10000) {
        sLastBattTick = millis();
        hal_update_battery();
        if (sState == ViewState::ChargeMode || sState == ViewState::SdList) {
            drawScreen();
        }
    }

    KeyInput k = hal_poll_key();
    if (k.action == NavAction::None) {
        delay(8);
        return;
    }

    if (sState == ViewState::ChargeMode) {
        hal_set_dim_mode(false);
        sState = ViewState::SdList;
        drawScreen();
        return;
    }

    if (k.action == NavAction::ToggleDim || k.action == NavAction::Screenshot) {
        drawScreen();
        return;
    }

    if (sState == ViewState::WifiProvision) {
        if (k.action == NavAction::Back) {
            sState = ViewState::SdList;
        } else if (k.action == NavAction::Backspace && sSetupLen > 0) {
            sSetupBuf[--sSetupLen] = '\0';
        } else if (k.action == NavAction::Enter) {
            if (sSetupField == 0) {
                strncpy(sStaSsid, sSetupBuf, sizeof(sStaSsid) - 1);
                enterSetupField(1);
            } else if (sSetupField == 1) {
                strncpy(sStaPass, sSetupBuf, sizeof(sStaPass) - 1);
                enterSetupField(2);
            } else {
                strncpy(sCatalogUrl, sSetupBuf, sizeof(sCatalogUrl) - 1);
                saveNvsConfig();
                sState = ViewState::SdList;
                snprintf(sStatusMsg, sizeof(sStatusMsg), "NVS config saved");
            }
        } else if (k.action == NavAction::Char && sSetupLen + 1 < sizeof(sSetupBuf)) {
            sSetupBuf[sSetupLen++] = k.ch;
            sSetupBuf[sSetupLen] = '\0';
        }
        drawScreen();
        return;
    }

    if (sState == ViewState::WebUiAp) {
        if (k.action == NavAction::Back) {
            stopRadios();
            sState = ViewState::SdList;
            drawScreen();
        }
        return;
    }

    if (sState == ViewState::OtaCatalog) {
        if (k.action == NavAction::Back) {
            stopRadios();
            sState = ViewState::SdList;
        } else if (k.action == NavAction::Up || k.ch == 'w') {
            if (sOtaSel > 0) --sOtaSel;
        } else if (k.action == NavAction::Down || k.ch == 's') {
            if (sOtaSel + 1 < static_cast<int>(sOtaCount)) ++sOtaSel;
        } else if (k.action == NavAction::Enter && sOtaCount > 0) {
            downloadOtaAndSave(sOtaApps[sOtaSel]);
        }
        drawScreen();
        return;
    }

    // Main SD List state
    if (k.action == NavAction::Up || k.ch == 'w') {
        if (sSdSel > 0) --sSdSel;
    } else if (k.action == NavAction::Down || k.ch == 's') {
        if (sSdSel + 1 < static_cast<int>(sSdCount)) ++sSdSel;
    } else if (k.action == NavAction::Enter && sSdCount > 0) {
        flashSdAppAndBoot(sSdApps[sSdSel].name);
    } else if (k.ch == 'u' || k.ch == 'U') {
        startSoftApWebUi();
    } else if (k.ch == 'o' || k.ch == 'O') {
        sState = ViewState::OtaCatalog;
        connectStaAndFetchCatalog();
    } else if (k.ch == 'c' || k.ch == 'C') {
        stopRadios();
        hal_set_dim_mode(true);
        sState = ViewState::ChargeMode;
    } else if (k.ch == 'w' || k.ch == 'W') {
        enterSetupField(0);
    } else if (k.ch == 'r' || k.ch == 'R') {
        scanSdApps();
    } else if (k.ch == 'm' || k.ch == 'M') {
        hal_set_muted(!hal_status().audio_muted);
    }
    drawScreen();
}
