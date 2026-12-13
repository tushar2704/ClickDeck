#include <Arduino.h>
#include <ClickDeckCore.h>
#include <WiFi.h>

#include "slateos_logic.h"

using namespace clickdeck;
using namespace clickdeck::slateos;

namespace {

struct SlateContext {
    uint8_t themeIdx = 0;
    SharedClipboard clipboard;
    WifiBackoff wifiBackoff;
    char wifiSsid[33]{};
    char wifiPass[65]{};
    bool wifiEnabled = false;
    bool needRedraw = true;

    const ThemePalette& theme() const { return kThemes[themeIdx % 5]; }
};

SlateContext sCtx;

// Modular C++ App Registry Interface
class ISlateApp {
public:
    virtual ~ISlateApp() = default;
    virtual const char* title() const = 0;
    virtual void onEnter(SlateContext&) {}
    virtual void onTick(SlateContext&) {}
    virtual void onKey(SlateContext&, const KeyInput&) {}
    virtual void onDraw(SlateContext&) = 0;
};

// 1. Notes Applet (NVS-persisted scratchpad + shared clipboard copy/paste)
class NotesApp : public ISlateApp {
public:
    const char* title() const override { return "Notes"; }
    void onEnter(SlateContext&) override {
        NvsStore nvs;
        if (nvs.begin("clk_sl_n", true)) {
            nvs.getStr("note", buf_, sizeof(buf_), "Cardputer-Adv Note");
            len_ = strlen(buf_);
            nvs.end();
        }
    }
    void onKey(SlateContext& ctx, const KeyInput& k) override {
        if (k.ctrl && (k.ch == 'c' || k.ch == 'C')) {
            ctx.clipboard.set(buf_);
            ui_draw_toast("Copied to Clipboard", ctx.theme().ok, ctx.theme());
            return;
        }
        if (k.ctrl && (k.ch == 'v' || k.ch == 'V') && !ctx.clipboard.empty()) {
            size_t avail = sizeof(buf_) - 1 - len_;
            size_t add = ctx.clipboard.length() < avail ? ctx.clipboard.length() : avail;
            memcpy(buf_ + len_, ctx.clipboard.get(), add);
            len_ += add;
            buf_[len_] = '\0';
        } else if (k.action == NavAction::Backspace && len_ > 0) {
            buf_[--len_] = '\0';
        } else if (k.action == NavAction::Enter && len_ + 1 < sizeof(buf_)) {
            buf_[len_++] = '\n';
            buf_[len_] = '\0';
        } else if (k.action == NavAction::Char && len_ + 1 < sizeof(buf_)) {
            buf_[len_++] = k.ch;
            buf_[len_] = '\0';
        }
        NvsStore nvs;
        if (nvs.begin("clk_sl_n", false)) {
            nvs.putStr("note", buf_);
            nvs.end();
        }
        ctx.needRedraw = true;
    }
    void onDraw(SlateContext& ctx) override {
        auto& d = M5Cardputer.Display;
        const auto& th = ctx.theme();
        d.setTextColor(th.text, th.bg);
        d.setTextWrap(true);
        d.setCursor(6, kBodyY + 6);
        d.print(buf_);
        d.print("_");
        d.setTextWrap(false);
    }
private:
    char buf_[512]{};
    size_t len_ = 0;
};

// 2. Calculator Applet
class CalcApp : public ISlateApp {
public:
    const char* title() const override { return "Calc"; }
    void onKey(SlateContext& ctx, const KeyInput& k) override {
        if (k.ctrl && (k.ch == 'c' || k.ch == 'C') && res_[0]) {
            ctx.clipboard.set(res_);
            ui_draw_toast("Result copied", ctx.theme().ok, ctx.theme());
            return;
        }
        if (k.action == NavAction::Enter) {
            double v = 0.0;
            if (evalExpression(expr_, v)) snprintf(res_, sizeof(res_), "= %.6g", v);
            else snprintf(res_, sizeof(res_), "Syntax Error");
        } else if (k.action == NavAction::Backspace && len_ > 0) {
            expr_[--len_] = '\0';
        } else if (k.action == NavAction::Char && len_ + 1 < sizeof(expr_)) {
            expr_[len_++] = k.ch;
            expr_[len_] = '\0';
        }
        ctx.needRedraw = true;
    }
    void onDraw(SlateContext& ctx) override {
        auto& d = M5Cardputer.Display;
        const auto& th = ctx.theme();
        d.fillRect(6, kBodyY + 10, kScreenW - 12, 22, th.surface);
        d.drawRect(6, kBodyY + 10, kScreenW - 12, 22, th.border);
        d.setTextColor(th.text, th.surface);
        d.setCursor(10, kBodyY + 17);
        d.print(expr_);
        d.print("_");
        d.setTextSize(2);
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(10, kBodyY + 46);
        d.print(res_);
        d.setTextSize(1);
    }
private:
    char expr_[64]{};
    size_t len_ = 0;
    char res_[32] = "= 0";
};

// 3. File Explorer Applet (microSD via xSpiBusMutex)
class FilesApp : public ISlateApp {
public:
    const char* title() const override { return "Files"; }
    void onEnter(SlateContext&) override { scanDir(); }
    void onKey(SlateContext& ctx, const KeyInput& k) override {
        if (k.action == NavAction::Up && sel_ > 0) --sel_;
        else if (k.action == NavAction::Down && sel_ + 1 < count_) ++sel_;
        else if (k.ctrl && (k.ch == 'c' || k.ch == 'C') && count_ > 0) {
            ctx.clipboard.set(names_[sel_]);
            ui_draw_toast("Filename copied", ctx.theme().ok, ctx.theme());
            return;
        } else if (k.ch == 'r' || k.ch == 'R') {
            scanDir();
        }
        ctx.needRedraw = true;
    }
    void onDraw(SlateContext& ctx) override {
        auto& d = M5Cardputer.Display;
        const auto& th = ctx.theme();
        if (count_ == 0) {
            d.setTextColor(th.muted, th.bg);
            d.setCursor(10, kBodyY + 28);
            d.print("No microSD or empty root. [R] Retry");
            return;
        }
        int start = sel_ >= 6 ? sel_ - 5 : 0;
        for (int i = 0; i < 6 && start + i < count_; ++i) {
            int idx = start + i;
            int16_t ry = kBodyY + 4 + i * 15;
            bool s = (idx == sel_);
            if (s) d.fillRect(4, ry, kScreenW - 8, 13, th.surface_alt);
            d.setTextColor(s ? th.accent_amber : th.text, s ? th.surface_alt : th.bg);
            d.setCursor(8, ry + 2);
            d.printf("%s %-24.24s %5luB", isDir_[idx] ? "[D]" : "   ", names_[idx], static_cast<unsigned long>(sizes_[idx]));
        }
    }
private:
    void scanDir() {
        count_ = 0;
        sel_ = 0;
        if (!hal_sd_mount()) return;
        ScopedSpiLock lock(kPinSdCs);
        if (!lock.acquired()) return;
        File dir = SD.open("/");
        while (dir && count_ < 32) {
            File f = dir.openNextFile();
            if (!f) break;
            strncpy(names_[count_], f.name(), 31);
            names_[count_][31] = '\0';
            isDir_[count_] = f.isDirectory();
            sizes_[count_] = static_cast<uint32_t>(f.size());
            ++count_;
            f.close();
        }
        if (dir) dir.close();
    }
    char names_[32][32]{};
    bool isDir_[32]{};
    uint32_t sizes_[32]{};
    int count_ = 0;
    int sel_ = 0;
};

// 4. Shared Clipboard Applet
class ClipApp : public ISlateApp {
public:
    const char* title() const override { return "Clipbrd"; }
    void onKey(SlateContext& ctx, const KeyInput& k) override {
        if (k.ch == 'x' || k.ch == 'X') {
            ctx.clipboard.clear();
            ctx.needRedraw = true;
        }
    }
    void onDraw(SlateContext& ctx) override {
        auto& d = M5Cardputer.Display;
        const auto& th = ctx.theme();
        d.setTextColor(th.accent_cyan, th.bg);
        d.setCursor(8, kBodyY + 6);
        d.printf("Shared Clipboard (%u / %u B) | [X] Clear",
                 static_cast<unsigned>(ctx.clipboard.length()),
                 static_cast<unsigned>(kClipboardCap));
        d.setTextColor(th.text, th.bg);
        d.setTextWrap(true);
        d.setCursor(8, kBodyY + 24);
        d.print(ctx.clipboard.empty() ? "(empty)" : ctx.clipboard.get());
        d.setTextWrap(false);
    }
};

// 5. Timer / Stopwatch Applet
class TimerApp : public ISlateApp {
public:
    const char* title() const override { return "Timer"; }
    void onTick(SlateContext& ctx) override {
        if (running_ && millis() - lastDraw_ >= 250) {
            lastDraw_ = millis();
            ctx.needRedraw = true;
        }
    }
    void onKey(SlateContext& ctx, const KeyInput& k) override {
        if (k.action == NavAction::Space || k.action == NavAction::Enter) {
            if (!running_) { startMs_ = millis() - elapsedMs_; running_ = true; }
            else { elapsedMs_ = millis() - startMs_; running_ = false; }
        } else if (k.ch == 'r' || k.ch == 'R') {
            running_ = false;
            elapsedMs_ = 0;
        }
        ctx.needRedraw = true;
    }
    void onDraw(SlateContext& ctx) override {
        auto& d = M5Cardputer.Display;
        const auto& th = ctx.theme();
        uint32_t ms = running_ ? (millis() - startMs_) : elapsedMs_;
        uint32_t sec = ms / 1000;
        d.setTextSize(2);
        d.setTextColor(running_ ? th.ok : th.accent_amber, th.bg);
        d.setCursor(44, kBodyY + 34);
        d.printf("%02lu:%02lu.%1lu", static_cast<unsigned long>(sec / 60),
                 static_cast<unsigned long>(sec % 60), static_cast<unsigned long>((ms % 1000) / 100));
        d.setTextSize(1);
        d.setTextColor(th.muted, th.bg);
        d.setCursor(44, kBodyY + 64);
        d.print("[Space] Start/Stop  [R] Reset");
    }
private:
    bool running_ = false;
    uint32_t startMs_ = 0, elapsedMs_ = 0, lastDraw_ = 0;
};

// 6. Settings & 5-Theme Switcher + Wi-Fi NVS Provisioning
class SettingsApp : public ISlateApp {
public:
    const char* title() const override { return "Settings"; }
    void onKey(SlateContext& ctx, const KeyInput& k) override {
        if (editing_) {
            if (k.action == NavAction::Back) editing_ = false;
            else if (k.action == NavAction::Backspace && elen_ > 0) ebuf_[--elen_] = '\0';
            else if (k.action == NavAction::Enter) {
                if (efield_ == 0) {
                    strncpy(ctx.wifiSsid, ebuf_, sizeof(ctx.wifiSsid) - 1);
                    efield_ = 1;
                    strncpy(ebuf_, ctx.wifiPass, sizeof(ebuf_) - 1);
                    elen_ = strlen(ebuf_);
                } else {
                    strncpy(ctx.wifiPass, ebuf_, sizeof(ctx.wifiPass) - 1);
                    ctx.wifiEnabled = strlen(ctx.wifiSsid) > 0;
                    NvsStore nvs;
                    if (nvs.begin("clk_sl", false)) {
                        nvs.putStr("ssid", ctx.wifiSsid);
                        nvs.putStr("pass", ctx.wifiPass);
                        nvs.end();
                    }
                    editing_ = false;
                    if (ctx.wifiEnabled) WiFi.begin(ctx.wifiSsid, ctx.wifiPass);
                }
            } else if (k.action == NavAction::Char && elen_ + 1 < sizeof(ebuf_)) {
                ebuf_[elen_++] = k.ch;
                ebuf_[elen_] = '\0';
            }
            ctx.needRedraw = true;
            return;
        }
        if (k.ch == 't' || k.ch == 'T' || k.action == NavAction::Right) {
            ctx.themeIdx = (ctx.themeIdx + 1) % 5;
            NvsStore nvs;
            if (nvs.begin("clk_sl", false)) { nvs.putU8("theme", ctx.themeIdx); nvs.end(); }
            hal_audio_tone(880, 25);
        } else if (k.ch == 'w' || k.ch == 'W') {
            editing_ = true;
            efield_ = 0;
            strncpy(ebuf_, ctx.wifiSsid, sizeof(ebuf_) - 1);
            elen_ = strlen(ebuf_);
        }
        ctx.needRedraw = true;
    }
    void onDraw(SlateContext& ctx) override {
        auto& d = M5Cardputer.Display;
        const auto& th = ctx.theme();
        d.setTextColor(th.accent_amber, th.bg);
        d.setCursor(8, kBodyY + 10);
        d.printf("[T] Theme: %s (%u/5)", th.name, ctx.themeIdx + 1);
        d.setTextColor(th.text, th.bg);
        d.setCursor(8, kBodyY + 28);
        d.printf("[W] Wi-Fi SSID: %s", ctx.wifiSsid[0] ? ctx.wifiSsid : "(not set)");
        d.setCursor(8, kBodyY + 44);
        d.printf("Free Heap: %lu KB", static_cast<unsigned long>(ESP.getFreeHeap() / 1024));
        if (editing_) {
            d.fillRect(8, kBodyY + 62, kScreenW - 16, 20, th.surface);
            d.drawRect(8, kBodyY + 62, kScreenW - 16, 20, th.accent_cyan);
            d.setTextColor(th.accent_cyan, th.surface);
            d.setCursor(12, kBodyY + 68);
            d.printf("%s: %s_", efield_ == 0 ? "SSID" : "PASS", efield_ == 0 ? ebuf_ : "***");
        }
    }
private:
    bool editing_ = false;
    uint8_t efield_ = 0;
    char ebuf_[65]{};
    size_t elen_ = 0;
};

NotesApp sNotes;
CalcApp sCalc;
FilesApp sFiles;
ClipApp sClip;
TimerApp sTimer;
SettingsApp sSettings;

ISlateApp* kRegistry[] = {&sNotes, &sCalc, &sFiles, &sClip, &sTimer, &sSettings};
constexpr int kAppCount = 6;
int sActiveApp = -1;  // -1 = Launcher Home

void drawHome() {
    auto& d = M5Cardputer.Display;
    const auto& th = sCtx.theme();
    ui_draw_status_bar("SlateOS", th);
    ui_clear_body(th);
    d.setTextSize(1);

    for (int i = 0; i < kAppCount; ++i) {
        int col = i % 2;
        int row = i / 2;
        int16_t bx = 8 + col * 114;
        int16_t by = kBodyY + 8 + row * 26;
        d.fillRoundRect(bx, by, 108, 22, 4, th.surface);
        d.drawRoundRect(bx, by, 108, 22, 4, th.border);
        d.setTextColor(th.accent_amber, th.surface);
        d.setCursor(bx + 6, by + 7);
        d.printf("[%d]", i + 1);
        d.setTextColor(th.text, th.surface);
        d.setCursor(bx + 28, by + 7);
        d.print(kRegistry[i]->title());
    }
    d.setTextColor(th.muted, th.bg);
    d.setCursor(8, kBodyY + 88);
    d.printf("Theme: %s | Heap: %luK", th.name, static_cast<unsigned long>(ESP.getFreeHeap() / 1024));

    const KeyHint hints[] = {{"1-6", "Open"}, {"T", "Theme"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 3, th);
}

void drawActive() {
    if (sActiveApp < 0) {
        drawHome();
        return;
    }
    const auto& th = sCtx.theme();
    ui_draw_status_bar(kRegistry[sActiveApp]->title(), th);
    ui_clear_body(th);
    kRegistry[sActiveApp]->onDraw(sCtx);
    const KeyHint hints[] = {{"Esc", "Home"}, {"Ctrl+C", "Copy"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 3, th);
}

}  // namespace

void setup() {
    hal_begin("SlateOS");
    NvsStore nvs;
    if (nvs.begin("clk_sl", true)) {
        sCtx.themeIdx = nvs.getU8("theme", 0) % 5;
        nvs.getStr("ssid", sCtx.wifiSsid, sizeof(sCtx.wifiSsid), "");
        nvs.getStr("pass", sCtx.wifiPass, sizeof(sCtx.wifiPass), "");
        nvs.end();
    }
    if (sCtx.wifiSsid[0]) {
        sCtx.wifiEnabled = true;
        WiFi.mode(WIFI_STA);
        WiFi.begin(sCtx.wifiSsid, sCtx.wifiPass);
        hal_status().radio = RadioBadge::StaConnecting;
    }
    drawHome();
}

void loop() {
    // Low-RAM background Wi-Fi auto-reconnect
    if (sCtx.wifiEnabled) {
        if (WiFi.status() == WL_CONNECTED) {
            if (hal_status().radio != RadioBadge::StaConnected) {
                hal_status().radio = RadioBadge::StaConnected;
                sCtx.wifiBackoff.onConnected();
                sCtx.needRedraw = true;
            }
        } else {
            if (hal_status().radio == RadioBadge::StaConnected) {
                hal_status().radio = RadioBadge::StaConnecting;
                sCtx.wifiBackoff.onDisconnect(millis());
                sCtx.needRedraw = true;
            } else if (sCtx.wifiBackoff.shouldRetry(millis(), ESP.getFreeHeap())) {
                sCtx.wifiBackoff.onDisconnect(millis());
                WiFi.reconnect();
            }
        }
    }

    if (sActiveApp >= 0) {
        kRegistry[sActiveApp]->onTick(sCtx);
    }

    KeyInput k = hal_poll_key();
    if (k.action != NavAction::None) {
        if (k.action == NavAction::ToggleDim || k.action == NavAction::Screenshot) {
            sCtx.needRedraw = true;
        } else if (sActiveApp < 0) {
            if (k.ch >= '1' && k.ch <= '6') {
                sActiveApp = k.ch - '1';
                kRegistry[sActiveApp]->onEnter(sCtx);
                sCtx.needRedraw = true;
            } else if (k.ch == 't' || k.ch == 'T') {
                sCtx.themeIdx = (sCtx.themeIdx + 1) % 5;
                NvsStore nvs;
                if (nvs.begin("clk_sl", false)) { nvs.putU8("theme", sCtx.themeIdx); nvs.end(); }
                sCtx.needRedraw = true;
            }
        } else {
            if (k.action == NavAction::Back) {
                sActiveApp = -1;
                sCtx.needRedraw = true;
            } else {
                kRegistry[sActiveApp]->onKey(sCtx, k);
            }
        }
    }

    if (sCtx.needRedraw) {
        sCtx.needRedraw = false;
        drawActive();
    }
    delay(8);
}
