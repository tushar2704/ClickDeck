#include "hal_adv.h"

#ifndef CLICKDECK_NATIVE_TEST

#include <math.h>
#include "storage_nvs.h"

namespace clickdeck {

static SemaphoreHandle_t sSpiMutex = nullptr;
static SPIClass sSharedSpi(HSPI);
static HalStatus sStatus{};
static uint32_t sLastShakeMs = 0;
static bool sSpiInitialized = false;

HalStatus& hal_status() {
    return sStatus;
}

static void init_shared_spi_pins() {
    if (sSpiInitialized) return;
    pinMode(kPinSdCs, OUTPUT);
    digitalWrite(kPinSdCs, HIGH);
    pinMode(kPinExtCs, OUTPUT);
    digitalWrite(kPinExtCs, HIGH);
    sSharedSpi.begin(kPinSpiSck, kPinSpiMiso, kPinSpiMosi, -1);
    sSpiInitialized = true;
}

void hal_begin(const char* /*appName*/) {
    if (!sSpiMutex) {
        sSpiMutex = xSemaphoreCreateMutex();
    }

    auto cfg = M5.config();
    cfg.serial_baudrate = 115200;
    cfg.internal_imu = true;
    cfg.internal_spk = true;
    cfg.internal_mic = false;
    M5Cardputer.begin(cfg, true);

    M5Cardputer.Display.setRotation(1);
    M5Cardputer.Display.setTextWrap(false);

    // Load saved brightness & mute from NVS
    NvsStore nvs;
    if (nvs.begin("clk_sys", true)) {
        sStatus.user_brightness = nvs.getU8("bright", 128);
        sStatus.audio_muted = nvs.getU8("muted", 0) != 0;
        nvs.end();
    }
    M5Cardputer.Display.setBrightness(sStatus.user_brightness);

    M5Cardputer.Speaker.begin();
    M5Cardputer.Speaker.setVolume(sStatus.audio_muted ? 0 : 128);

    init_shared_spi_pins();
    hal_update_battery();
}

bool hal_spi_acquire(int activeCsPin, uint32_t timeoutMs) {
    if (!sSpiMutex) {
        sSpiMutex = xSemaphoreCreateMutex();
    }
    if (xSemaphoreTake(sSpiMutex, pdMS_TO_TICKS(timeoutMs)) != pdTRUE) {
        return false;
    }
    init_shared_spi_pins();
    // Pull the other CS HIGH before activating target CS
    if (activeCsPin != kPinSdCs) digitalWrite(kPinSdCs, HIGH);
    if (activeCsPin != kPinExtCs) digitalWrite(kPinExtCs, HIGH);
    return true;
}

void hal_spi_release(int activeCsPin) {
    if (activeCsPin >= 0) {
        digitalWrite(activeCsPin, HIGH);
    }
    digitalWrite(kPinSdCs, HIGH);
    digitalWrite(kPinExtCs, HIGH);
    if (sSpiMutex) {
        xSemaphoreGive(sSpiMutex);
    }
}

namespace {
struct SdMountArgs {
    SemaphoreHandle_t doneSem;
    bool ok;
};

void sdMountTask(void* param) {
    auto* args = static_cast<SdMountArgs*>(param);
    args->ok = false;
    if (hal_spi_acquire(kPinSdCs, 2500)) {
        args->ok = SD.begin(kPinSdCs, sSharedSpi, 20000000);
        hal_spi_release(kPinSdCs);
    }
    xSemaphoreGive(args->doneSem);
    vTaskDelete(nullptr);
}
}  // namespace

bool hal_sd_mount(uint32_t timeoutMs) {
    if (sStatus.sd_mounted) return true;
    SdMountArgs args{};
    args.doneSem = xSemaphoreCreateBinary();
    if (!args.doneSem) return false;

    // GEMINI.md Rule 2: SD init tasks MUST have >= 8192 bytes stack.
    BaseType_t created = xTaskCreatePinnedToCore(
        sdMountTask,
        "clk_sd_mnt",
        8192,
        &args,
        1,
        nullptr,
        1
    );
    if (created != pdPASS) {
        vSemaphoreDelete(args.doneSem);
        return false;
    }

    xSemaphoreTake(args.doneSem, pdMS_TO_TICKS(timeoutMs));
    vSemaphoreDelete(args.doneSem);
    sStatus.sd_mounted = args.ok;
    return args.ok;
}

void hal_sd_unmount() {
    if (!sStatus.sd_mounted) return;
    if (hal_spi_acquire(kPinSdCs, 1000)) {
        SD.end();
        hal_spi_release(kPinSdCs);
    }
    sStatus.sd_mounted = false;
}

void hal_set_dim_mode(bool enable) {
    sStatus.dim_mode = enable;
    if (enable) {
        setCpuFrequencyMhz(80);
        M5Cardputer.Display.setBrightness(13);  // ~5% of 255
    } else {
        setCpuFrequencyMhz(240);
        M5Cardputer.Display.setBrightness(sStatus.user_brightness);
    }
}

void hal_toggle_dim_mode() {
    hal_set_dim_mode(!sStatus.dim_mode);
}

uint8_t hal_update_battery() {
    int32_t lvl = M5Cardputer.Power.getBatteryLevel();
    if (lvl < 0) lvl = 0;
    if (lvl > 100) lvl = 100;
    sStatus.battery_pct = static_cast<uint8_t>(lvl);
    return sStatus.battery_pct;
}

void hal_audio_tone(uint16_t freqHz, uint32_t durationMs, uint8_t volume) {
    if (sStatus.audio_muted || freqHz == 0) return;
    M5Cardputer.Speaker.setVolume(volume);
    M5Cardputer.Speaker.tone(freqHz, durationMs);
}

void hal_set_muted(bool muted) {
    sStatus.audio_muted = muted;
    M5Cardputer.Speaker.setVolume(muted ? 0 : 128);
    NvsStore nvs;
    if (nvs.begin("clk_sys", false)) {
        nvs.putU8("muted", muted ? 1 : 0);
        nvs.end();
    }
}

bool hal_imu_accel(float& ax, float& ay, float& az) {
    return M5.Imu.getAccel(&ax, &ay, &az);
}

bool hal_imu_gyro(float& gx, float& gy, float& gz) {
    return M5.Imu.getGyro(&gx, &gy, &gz);
}

bool hal_imu_shake(float thresholdG, uint32_t cooldownMs) {
    uint32_t now = millis();
    if (now - sLastShakeMs < cooldownMs) return false;
    float ax = 0, ay = 0, az = 0;
    if (!M5.Imu.getAccel(&ax, &ay, &az)) return false;
    float mag = sqrtf(ax * ax + ay * ay + az * az);
    if (mag >= thresholdG) {
        sLastShakeMs = now;
        return true;
    }
    return false;
}

void hal_rgb_power_enable() {
    pinMode(kPinRgbGate, OUTPUT);
    digitalWrite(kPinRgbGate, HIGH);
}

bool hal_return_to_boothub() {
    const esp_partition_t* running = esp_ota_get_running_partition();
    const esp_partition_t* factory = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, nullptr);
    if (!factory || (running && running->address == factory->address)) {
        return false;
    }
    if (esp_ota_set_boot_partition(factory) == ESP_OK) {
        delay(50);
        esp_restart();
        return true;
    }
    return false;
}

void hal_screenshot_dump() {
#ifdef SCREENSHOT_DEBUG
    constexpr int w = 240;
    constexpr int h = 135;
    uint16_t rowBuf[w];
    Serial.printf("\nCLKIMG1 %d %d\n", w, h);
    for (int y = 0; y < h; ++y) {
        M5Cardputer.Display.readRect(0, y, w, 1, rowBuf);
        Serial.write(reinterpret_cast<const uint8_t*>(rowBuf), sizeof(rowBuf));
    }
    Serial.println("\nCLKIMG_END");
#endif
}

KeyInput hal_poll_key() {
    M5Cardputer.update();

#ifdef SCREENSHOT_DEBUG
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        if (cmd == "SCREENSHOT") {
            hal_screenshot_dump();
        }
    }
#endif

    KeyInput out{};
    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) {
        return out;
    }

    auto& ks = M5Cardputer.Keyboard.keysState();
    char raw = ks.word.empty() ? 0 : ks.word[0];

    out.fn = ks.fn;
    out.ctrl = ks.ctrl;
    out.shift = ks.shift;
    out.opt = ks.opt;
    out.ch = raw;
    out.action = mapKeyAction(raw, ks.fn, ks.ctrl, ks.enter, ks.del, ks.tab, ks.space);

    if (out.action == NavAction::ToggleDim) {
        hal_toggle_dim_mode();
    } else if (out.action == NavAction::Screenshot) {
        hal_screenshot_dump();
    } else if (out.action == NavAction::ReturnBootHub) {
        hal_return_to_boothub();
    }

    return out;
}

}  // namespace clickdeck

#endif  // CLICKDECK_NATIVE_TEST
