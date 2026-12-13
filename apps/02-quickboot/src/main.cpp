#include <Arduino.h>
#include <ClickDeckCore.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

#include "quickboot_logic.h"

using namespace clickdeck;
using namespace clickdeck::quickboot;

namespace {

AppEntry sApps[kMaxApps]{};
size_t sAppCount = 0;
FilteredEntry sFiltered[kMaxApps]{};
size_t sFiltCount = 0;
int sSel = 0;

uint32_t sFavHashes[kMaxFavs]{};
uint8_t sFavCount = 0;
char sLastApp[48]{};
uint8_t sTimeoutSec = 3;
bool sCountdownActive = false;
uint32_t sCountdownStartMs = 0;

char sQuery[32]{};
size_t sQueryLen = 0;
char sStatusMsg[48] = "Ready";

void loadNvs() {
    NvsStore nvs;
    if (nvs.begin("clk_qb", true)) {
        nvs.getStr("last", sLastApp, sizeof(sLastApp), "");
        sTimeoutSec = nvs.getU8("tmo", 3);
        sFavCount = nvs.getU8("fav_n", 0);
        if (sFavCount > kMaxFavs) sFavCount = kMaxFavs;
        if (sFavCount > 0) {
            nvs.getBytes("favs", sFavHashes, sFavCount * sizeof(uint32_t));
        }
        nvs.end();
    }
}

void saveNvsFavs() {
    NvsStore nvs;
    if (nvs.begin("clk_qb", false)) {
        nvs.putU8("fav_n", sFavCount);
        if (sFavCount > 0) nvs.putBytes("favs", sFavHashes, sFavCount * sizeof(uint32_t));
        nvs.end();
    }
}

void saveLastApp(const char* name) {
    NvsStore nvs;
    if (nvs.begin("clk_qb", false)) {
        nvs.putStr("last", name);
        nvs.putU8("tmo", sTimeoutSec);
        nvs.end();
    }
}

void applyFilter() {
    sFiltCount = filterAndSortApps(sApps, sAppCount, sQuery, sFiltered, kMaxApps);
    if (sSel >= static_cast<int>(sFiltCount)) {
        sSel = sFiltCount > 0 ? static_cast<int>(sFiltCount) - 1 : 0;
    }
}

void scanApps() {
    sAppCount = 0;
    if (!hal_sd_mount()) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "No microSD");
        applyFilter();
        return;
    }
    ScopedSpiLock lock(kPinSdCs);
    if (!lock.acquired()) return;

    File dir = SD.open("/apps");
    if (!dir || !dir.isDirectory()) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Missing /apps");
        applyFilter();
        return;
    }
    while (sAppCount < kMaxApps) {
        File f = dir.openNextFile();
        if (!f) break;
        if (!f.isDirectory()) {
            const char* fn = f.name();
            const char* base = fn;
            for (const char* p = fn; *p; ++p) {
                if (*p == '/' || *p == '\\') base = p + 1;
            }
            size_t len = strlen(base);
            if (len > 4 && strcasecmp(base + len - 4, ".bin") == 0) {
                auto& e = sApps[sAppCount++];
                strncpy(e.name, base, sizeof(e.name) - 1);
                e.name[sizeof(e.name) - 1] = '\0';
                e.size = static_cast<uint32_t>(f.size());
                e.name_hash = fnv1a32(e.name);
                e.favorite = isFavHash(sFavHashes, sFavCount, e.name_hash);
            }
        }
        f.close();
    }
    dir.close();
    snprintf(sStatusMsg, sizeof(sStatusMsg), "%u apps indexed", static_cast<unsigned>(sAppCount));
    applyFilter();
}

bool bootApp(const char* name) {
    if (!name || !name[0]) return false;
    char path[64];
    snprintf(path, sizeof(path), "/apps/%s", name);

    const esp_partition_t* ota0 = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
    if (!ota0) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "No ota_0 partition");
        return false;
    }

    uint8_t buf[4096];
    uint32_t total = 0, written = 0;
    esp_ota_handle_t ota = 0;

    {
        ScopedSpiLock lock(kPinSdCs);
        if (!lock.acquired()) return false;
        File f = SD.open(path, FILE_READ);
        if (!f) {
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Open failed");
            return false;
        }
        total = static_cast<uint32_t>(f.size());
        if (total < 24 || total > ota0->size || f.read(buf, 1) != 1 || buf[0] != 0xE9) {
            f.close();
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Invalid .bin");
            return false;
        }
        f.seek(0);
        if (esp_ota_begin(ota0, total, &ota) != ESP_OK) {
            f.close();
            return false;
        }
        while (written < total) {
            size_t r = f.read(buf, sizeof(buf));
            if (r == 0) break;
            if (esp_ota_write(ota, buf, r) != ESP_OK) {
                esp_ota_abort(ota);
                f.close();
                return false;
            }
            written += static_cast<uint32_t>(r);
            ui_draw_progress(12, 62, 216, 16, static_cast<uint8_t>((written * 100ULL) / total), "QuickBoot...", kThemes[0]);
        }
        f.close();
    }

    if (written != total || esp_ota_end(ota) != ESP_OK || esp_ota_set_boot_partition(ota0) != ESP_OK) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Flash failed");
        return false;
    }

    saveLastApp(name);
    hal_audio_tone(1046, 60);
    delay(80);
    esp_restart();
    return true;
}

void drawUi() {
    const auto& th = kThemes[0];
    auto& d = M5Cardputer.Display;
    ui_draw_status_bar("QuickBoot", th);
    ui_clear_body(th);
    d.setTextSize(1);

    // Search bar
    d.fillRect(4, kBodyY + 2, kScreenW - 8, 15, th.surface);
    d.drawRect(4, kBodyY + 2, kScreenW - 8, 15, th.border);
    d.setTextColor(th.accent_amber, th.surface);
    d.setCursor(8, kBodyY + 6);
    d.print("> ");
    d.setTextColor(th.text, th.surface);
    d.print(sQuery);
    d.print("_");

    if (sCountdownActive && sLastApp[0]) {
        uint32_t elapsed = (millis() - sCountdownStartMs) / 1000;
        int rem = static_cast<int>(sTimeoutSec) - static_cast<int>(elapsed);
        if (rem < 0) rem = 0;
        d.setTextColor(th.accent_cyan, th.surface);
        d.setCursor(150, kBodyY + 6);
        d.printf("Auto: %ds", rem);
    }

    const int maxRows = 5;
    int start = (sSel >= maxRows) ? (sSel - maxRows + 1) : 0;
    for (int i = 0; i < maxRows && (start + i) < static_cast<int>(sFiltCount); ++i) {
        const auto& app = sApps[sFiltered[start + i].index];
        int16_t ry = kBodyY + 20 + i * 14;
        bool sel = (start + i == sSel);
        if (sel) d.fillRect(4, ry - 1, kScreenW - 8, 13, th.surface_alt);
        d.setTextColor(app.favorite ? th.accent_amber : th.muted, sel ? th.surface_alt : th.bg);
        d.setCursor(8, ry + 2);
        d.print(app.favorite ? "*" : " ");
        d.setTextColor(sel ? th.accent_cyan : th.text, sel ? th.surface_alt : th.bg);
        d.printf(" %-23.23s %4luK", app.name, static_cast<unsigned long>(app.size / 1024));
    }

    if (sFiltCount == 0) {
        d.setTextColor(th.muted, th.bg);
        d.setCursor(12, kBodyY + 34);
        d.print(sStatusMsg);
    }

    const KeyHint hints[] = {{"Type", "Filter"}, {"Ent", "Boot"}, {"Tab", "Fav"}, {"1", "Last"}};
    ui_draw_hint_bar(hints, 4, th);
}

}  // namespace

void setup() {
    hal_begin("QuickBoot");
    loadNvs();
    scanApps();
    if (sLastApp[0] && sTimeoutSec > 0) {
        for (size_t i = 0; i < sAppCount; ++i) {
            if (strcmp(sApps[i].name, sLastApp) == 0) {
                sCountdownActive = true;
                sCountdownStartMs = millis();
                break;
            }
        }
    }
    drawUi();
}

void loop() {
    static uint32_t lastSec = 0;
    if (sCountdownActive) {
        uint32_t elapsed = (millis() - sCountdownStartMs) / 1000;
        if (elapsed >= sTimeoutSec) {
            sCountdownActive = false;
            bootApp(sLastApp);
        } else if (elapsed != lastSec) {
            lastSec = elapsed;
            drawUi();
        }
    }

    KeyInput k = hal_poll_key();
    if (k.action == NavAction::None) {
        delay(8);
        return;
    }

    if (sCountdownActive && k.ch != '1') {
        sCountdownActive = false;
    }

    if (k.action == NavAction::ToggleDim || k.action == NavAction::Screenshot) {
        drawUi();
        return;
    }

    if (k.action == NavAction::Up) {
        if (sSel > 0) --sSel;
    } else if (k.action == NavAction::Down) {
        if (sSel + 1 < static_cast<int>(sFiltCount)) ++sSel;
    } else if (k.action == NavAction::Tab && sFiltCount > 0) {
        auto& app = sApps[sFiltered[sSel].index];
        app.favorite = toggleFavHash(sFavHashes, sFavCount, app.name_hash);
        saveNvsFavs();
        applyFilter();
        hal_audio_tone(app.favorite ? 1200 : 600, 30);
    } else if (k.action == NavAction::Enter && sFiltCount > 0) {
        bootApp(sApps[sFiltered[sSel].index].name);
    } else if (k.ch == '1' && sQueryLen == 0 && sLastApp[0]) {
        bootApp(sLastApp);
    } else if (k.action == NavAction::Backspace && sQueryLen > 0) {
        sQuery[--sQueryLen] = '\0';
        applyFilter();
    } else if (k.action == NavAction::Back) {
        sQueryLen = 0;
        sQuery[0] = '\0';
        applyFilter();
    } else if (k.action == NavAction::Char && sQueryLen + 1 < sizeof(sQuery)) {
        sQuery[sQueryLen++] = k.ch;
        sQuery[sQueryLen] = '\0';
        applyFilter();
    }
    drawUi();
}
