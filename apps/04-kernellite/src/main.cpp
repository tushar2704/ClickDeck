#include <Arduino.h>
#include <ClickDeckCore.h>
#include <esp_heap_caps.h>

#include "kernellite_logic.h"

using namespace clickdeck;
using namespace clickdeck::kernellite;

namespace {

constexpr size_t kTermLines = 48;
constexpr size_t kTermCols = 39;
constexpr size_t kHistSize = 16;

char sLines[kTermLines][kTermCols + 1]{};
size_t sLineHead = 0;
size_t sLineCount = 0;
int sScrollOffset = 0;

char sHist[kHistSize][96]{};
size_t sHistCount = 0;
int sHistPos = -1;

char sInput[96]{};
size_t sInputLen = 0;
char sSerialBuf[96]{};
size_t sSerialLen = 0;

char sCwd[128] = "/";
EnvTable sEnv;

void termPrint(const char* text) {
    if (!text) return;
    Serial.println(text);

    // Wrap into kTermCols lines
    size_t len = strlen(text);
    size_t pos = 0;
    do {
        size_t take = (len - pos) > kTermCols ? kTermCols : (len - pos);
        char* dst = sLines[sLineHead];
        memcpy(dst, text + pos, take);
        dst[take] = '\0';
        sLineHead = (sLineHead + 1) % kTermLines;
        if (sLineCount < kTermLines) ++sLineCount;
        pos += take;
    } while (pos < len);
    sScrollOffset = 0;
}

void termPrintf(const char* fmt, ...) {
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    termPrint(buf);
}

int execCommand(const char* rawLine, int depth = 0);

int cmdDiag() {
    uint32_t freeH = ESP.getFreeHeap();
    uint32_t maxBlk = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    float ax = 0, ay = 0, az = 0;
    bool imuOk = hal_imu_accel(ax, ay, az);
    bool sdOk = hal_sd_mount();
    termPrintf("CPU: %uMHz | Batt: %u%%", getCpuFrequencyMhz(), hal_update_battery());
    termPrintf("Heap: %luK | MaxBlk: %luK", static_cast<unsigned long>(freeH / 1024), static_cast<unsigned long>(maxBlk / 1024));
    termPrintf("SD: %s | BMI270: %s", sdOk ? "OK" : "NONE", imuOk ? "OK" : "ERR");
    if (imuOk) termPrintf("Accel: %.2f %.2f %.2f g", ax, ay, az);
    hal_audio_tone(880, 40);
    return 0;
}

int runBatchScript(const char* path, int depth) {
    if (depth > 4) {
        termPrint("err: max script depth");
        return 1;
    }
    if (!hal_sd_mount()) {
        termPrint("err: no SD");
        return 1;
    }
    char lines[32][96]{};
    size_t nLines = 0;
    {
        ScopedSpiLock lock(kPinSdCs);
        if (!lock.acquired()) return 1;
        File f = SD.open(path, FILE_READ);
        if (!f) {
            termPrintf("err: open %s", path);
            return 1;
        }
        while (f.available() && nLines < 32) {
            String l = f.readStringUntil('\n');
            l.trim();
            if (l.length() > 0 && l[0] != '#') {
                strncpy(lines[nLines], l.c_str(), 95);
                lines[nLines][95] = '\0';
                ++nLines;
            }
        }
        f.close();
    }
    int rc = 0;
    for (size_t i = 0; i < nLines; ++i) {
        rc = execCommand(lines[i], depth + 1);
    }
    return rc;
}

int execCommand(const char* rawLine, int depth) {
    char expanded[128]{};
    expandEnvVars(rawLine, sEnv, expanded, sizeof(expanded));

    char* argv[kMaxArgs]{};
    size_t argc = tokenizeArgs(expanded, argv, kMaxArgs);
    if (argc == 0) return 0;

    const char* cmd = argv[0];
    int rc = 0;

    if (strcmp(cmd, "help") == 0) {
        termPrint("ls cd pwd cat head mkdir rm cp mv");
        termPrint("touch stat df echo export unset env");
        termPrint("run diag beep clear");
    } else if (strcmp(cmd, "clear") == 0) {
        sLineCount = 0;
        sLineHead = 0;
    } else if (strcmp(cmd, "pwd") == 0) {
        termPrint(sCwd);
    } else if (strcmp(cmd, "echo") == 0) {
        char out[128]{};
        size_t pos = 0;
        for (size_t i = 1; i < argc && pos + 2 < sizeof(out); ++i) {
            pos += snprintf(out + pos, sizeof(out) - pos, "%s%s", i > 1 ? " " : "", argv[i]);
        }
        termPrint(out);
    } else if (strcmp(cmd, "export") == 0 && argc >= 2) {
        char* eq = strchr(argv[1], '=');
        if (eq) {
            *eq = '\0';
            sEnv.set(argv[1], eq + 1);
        } else if (argc >= 3) {
            sEnv.set(argv[1], argv[2]);
        } else {
            rc = 1;
        }
    } else if (strcmp(cmd, "unset") == 0 && argc >= 2) {
        rc = sEnv.unset(argv[1]) ? 0 : 1;
    } else if (strcmp(cmd, "env") == 0) {
        sEnv.forEach([](const char* k, const char* v) { termPrintf("%s=%s", k, v); });
    } else if (strcmp(cmd, "sleep") == 0 && argc >= 2) {
        uint32_t ms = static_cast<uint32_t>(atoi(argv[1]));
        delay(ms > 5000 ? 5000 : ms);
    } else if (strcmp(cmd, "beep") == 0) {
        uint16_t f = argc >= 2 ? static_cast<uint16_t>(atoi(argv[1])) : 880;
        uint32_t ms = argc >= 3 ? static_cast<uint32_t>(atoi(argv[2])) : 60;
        hal_audio_tone(f, ms);
    } else if (strcmp(cmd, "diag") == 0) {
        rc = cmdDiag();
    } else if (strcmp(cmd, "run") == 0 && argc >= 2) {
        char path[128];
        canonicalizePath(sCwd, argv[1], path, sizeof(path));
        rc = runBatchScript(path, depth);
    } else {
        // FAT32 VFS commands
        if (!hal_sd_mount()) {
            termPrint("err: no microSD");
            rc = 1;
        } else {
            char p1[128]{};
            canonicalizePath(sCwd, argc >= 2 ? argv[1] : ".", p1, sizeof(p1));
            ScopedSpiLock lock(kPinSdCs);
            if (!lock.acquired()) {
                termPrint("err: SPI busy");
                rc = 1;
            } else if (strcmp(cmd, "cd") == 0) {
                File d = SD.open(p1);
                if (d && d.isDirectory()) {
                    strncpy(sCwd, p1, sizeof(sCwd) - 1);
                } else {
                    termPrintf("cd: not dir: %s", p1);
                    rc = 1;
                }
                if (d) d.close();
            } else if (strcmp(cmd, "ls") == 0) {
                const char* target = argc >= 2 ? p1 : sCwd;
                File d = SD.open(target);
                if (!d || !d.isDirectory()) {
                    termPrintf("ls: bad path %s", target);
                    rc = 1;
                } else {
                    while (true) {
                        File f = d.openNextFile();
                        if (!f) break;
                        termPrintf("%c %-24.24s %lu", f.isDirectory() ? 'd' : '-', f.name(), static_cast<unsigned long>(f.size()));
                        f.close();
                    }
                    d.close();
                }
            } else if (strcmp(cmd, "cat") == 0 || strcmp(cmd, "head") == 0) {
                bool isHead = strcmp(cmd, "head") == 0;
                File f = SD.open(p1, FILE_READ);
                if (!f || f.isDirectory()) {
                    termPrintf("%s: bad file", cmd);
                    rc = 1;
                } else {
                    int maxL = isHead ? 8 : 64;
                    while (f.available() && maxL-- > 0) {
                        String l = f.readStringUntil('\n');
                        l.trim();
                        termPrint(l.c_str());
                    }
                    f.close();
                }
            } else if (strcmp(cmd, "mkdir") == 0 && argc >= 2) {
                rc = SD.mkdir(p1) ? 0 : 1;
            } else if (strcmp(cmd, "rm") == 0 && argc >= 2) {
                rc = SD.remove(p1) ? 0 : 1;
            } else if (strcmp(cmd, "touch") == 0 && argc >= 2) {
                File f = SD.open(p1, FILE_WRITE);
                if (f) f.close(); else rc = 1;
            } else if ((strcmp(cmd, "cp") == 0 || strcmp(cmd, "mv") == 0) && argc >= 3) {
                char p2[128]{};
                canonicalizePath(sCwd, argv[2], p2, sizeof(p2));
                if (strcmp(cmd, "mv") == 0) {
                    rc = SD.rename(p1, p2) ? 0 : 1;
                } else {
                    File src = SD.open(p1, FILE_READ);
                    File dst = SD.open(p2, FILE_WRITE);
                    if (!src || !dst) {
                        rc = 1;
                    } else {
                        uint8_t buf[512];
                        while (src.available()) {
                            size_t r = src.read(buf, sizeof(buf));
                            if (r > 0) dst.write(buf, r);
                        }
                    }
                    if (src) src.close();
                    if (dst) dst.close();
                }
            } else if (strcmp(cmd, "stat") == 0 && argc >= 2) {
                File f = SD.open(p1);
                if (!f) rc = 1;
                else {
                    termPrintf("%s | %s | %lu B", p1, f.isDirectory() ? "DIR" : "FILE", static_cast<unsigned long>(f.size()));
                    f.close();
                }
            } else if (strcmp(cmd, "df") == 0) {
                termPrintf("SD Used: %llu MB / %llu MB",
                           SD.usedBytes() / (1024ULL * 1024ULL),
                           SD.totalBytes() / (1024ULL * 1024ULL));
            } else {
                termPrintf("unknown: %s", cmd);
                rc = 127;
            }
        }
    }

    char rcBuf[12];
    snprintf(rcBuf, sizeof(rcBuf), "%d", rc);
    sEnv.set("?", rcBuf);
    return rc;
}

void drawConsole() {
    const auto& th = kThemes[0];
    auto& d = M5Cardputer.Display;
    ui_draw_status_bar("KernelLite", th);
    ui_clear_body(th);
    d.setTextSize(1);

    constexpr int visibleRows = 9;
    int total = static_cast<int>(sLineCount);
    int maxScroll = total > visibleRows ? total - visibleRows : 0;
    if (sScrollOffset > maxScroll) sScrollOffset = maxScroll;
    int startFromOldest = total - visibleRows - sScrollOffset;
    if (startFromOldest < 0) startFromOldest = 0;

    int oldestIdx = (static_cast<int>(sLineHead) - total + static_cast<int>(kTermLines)) % static_cast<int>(kTermLines);
    for (int i = 0; i < visibleRows && (startFromOldest + i) < total; ++i) {
        int idx = (oldestIdx + startFromOldest + i) % static_cast<int>(kTermLines);
        d.setTextColor(th.text, th.bg);
        d.setCursor(4, kBodyY + 3 + i * 10);
        d.print(sLines[idx]);
    }

    // Prompt line
    int16_t py = kBodyY + 94;
    d.setTextColor(th.accent_amber, th.bg);
    d.setCursor(4, py);
    d.printf("kl:%s> ", sCwd);
    d.setTextColor(th.accent_cyan, th.bg);
    d.print(sInput);
    d.print("_");

    const KeyHint hints[] = {{"Ent", "Run"}, {"Up/Dn", "Hist"}, {"Fn+C", "Dim"}};
    ui_draw_hint_bar(hints, 3, th);
}

void submitLine(const char* line) {
    if (!line || !line[0]) return;
    if (sHistCount < kHistSize) {
        strncpy(sHist[sHistCount++], line, 95);
    } else {
        for (size_t i = 1; i < kHistSize; ++i) memcpy(sHist[i - 1], sHist[i], 96);
        strncpy(sHist[kHistSize - 1], line, 95);
    }
    sHistPos = -1;
    termPrintf("kl> %s", line);
    execCommand(line);
}

}  // namespace

void setup() {
    hal_begin("KernelLite");
    hal_sd_mount();
    termPrint("KernelLite v1.0 (USB-CDC + LCD)");
    termPrint("Type 'help' or 'diag'");
    drawConsole();
}

void loop() {
    // Poll USB-CDC serial input
    while (Serial.available()) {
        char c = static_cast<char>(Serial.read());
        if (c == '\r' || c == '\n') {
            if (sSerialLen > 0) {
                sSerialBuf[sSerialLen] = '\0';
                submitLine(sSerialBuf);
                sSerialLen = 0;
                drawConsole();
            }
        } else if (c == 0x7F || c == '\b') {
            if (sSerialLen > 0) --sSerialLen;
        } else if (c >= 32 && sSerialLen + 1 < sizeof(sSerialBuf)) {
            sSerialBuf[sSerialLen++] = c;
        }
    }

    KeyInput k = hal_poll_key();
    if (k.action == NavAction::None) {
        delay(8);
        return;
    }

    if (k.action == NavAction::ToggleDim || k.action == NavAction::Screenshot) {
        drawConsole();
        return;
    }

    if (k.action == NavAction::Enter) {
        sInput[sInputLen] = '\0';
        submitLine(sInput);
        sInputLen = 0;
        sInput[0] = '\0';
    } else if (k.action == NavAction::Backspace && sInputLen > 0) {
        sInput[--sInputLen] = '\0';
    } else if (k.action == NavAction::Up && sHistCount > 0) {
        if (sHistPos < 0) sHistPos = static_cast<int>(sHistCount) - 1;
        else if (sHistPos > 0) --sHistPos;
        strncpy(sInput, sHist[sHistPos], sizeof(sInput) - 1);
        sInputLen = strlen(sInput);
    } else if (k.action == NavAction::Down && sHistPos >= 0) {
        if (sHistPos + 1 < static_cast<int>(sHistCount)) {
            ++sHistPos;
            strncpy(sInput, sHist[sHistPos], sizeof(sInput) - 1);
        } else {
            sHistPos = -1;
            sInput[0] = '\0';
        }
        sInputLen = strlen(sInput);
    } else if (k.action == NavAction::Char && sInputLen + 1 < sizeof(sInput)) {
        sInput[sInputLen++] = k.ch;
        sInput[sInputLen] = '\0';
    }
    drawConsole();
}
