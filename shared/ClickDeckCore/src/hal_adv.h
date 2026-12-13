#pragma once

#include <stdint.h>
#include <stddef.h>
#include "keyboard_nav.h"

#ifndef CLICKDECK_NATIVE_TEST
#include <M5Cardputer.h>
#include <SD.h>
#include <SPI.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#endif

namespace clickdeck {

// M5Stack Cardputer-Adv (K132-Adv) hardware pins from GEMINI.md
inline constexpr int kPinSdCs    = 12;
inline constexpr int kPinExtCs   = 5;
inline constexpr int kPinSpiSck  = 40;
inline constexpr int kPinSpiMosi = 14;
inline constexpr int kPinSpiMiso = 39;
inline constexpr int kPinExtRst  = 3;
inline constexpr int kPinExtInt  = 4;
inline constexpr int kPinExtBusy = 6;
inline constexpr int kPinIrTx    = 44;
inline constexpr int kPinBattAdc = 10;
inline constexpr int kPinRgbGate = 38;

enum class RadioBadge : uint8_t {
    Off = 0,
    StaConnecting,
    StaConnected,
    SoftAp,
    EspNow,
};

struct HalStatus {
    bool sd_mounted = false;
    bool dim_mode = false;
    bool audio_muted = false;
    bool headphone_present = false;
    RadioBadge radio = RadioBadge::Off;
    uint8_t battery_pct = 100;
    uint8_t user_brightness = 128;
};

#ifndef CLICKDECK_NATIVE_TEST

// Initializes M5Cardputer, TCA8418, ES8311, BMI270, SPI bus mutex, and NVS brightness.
void hal_begin(const char* appName = nullptr);

// Polls M5Cardputer & handles global Fn+C (Dim), Fn+P (Screenshot), Fn+Esc (BootHub).
KeyInput hal_poll_key();

// Shared SPI mutex protecting microSD (CS=12) and EXT Cap (CS=5) on SCK=40/MOSI=14/MISO=39.
bool hal_spi_acquire(int activeCsPin, uint32_t timeoutMs = 2000);
void hal_spi_release(int activeCsPin);

// Mounts microSD in a dedicated >=8192-byte FreeRTOS task under xSpiBusMutex.
bool hal_sd_mount(uint32_t timeoutMs = 4000);
void hal_sd_unmount();

// Charge-Safe Dim Mode (Fn+C): 80 MHz CPU + 5% backlight, or restore 240 MHz.
void hal_set_dim_mode(bool enable);
void hal_toggle_dim_mode();

// Power & audio feedback
uint8_t hal_update_battery();
void hal_audio_tone(uint16_t freqHz, uint32_t durationMs, uint8_t volume = 128);
void hal_set_muted(bool muted);

// BMI270 IMU helpers
bool hal_imu_accel(float& ax, float& ay, float& az);
bool hal_imu_gyro(float& gx, float& gy, float& gz);
bool hal_imu_shake(float thresholdG = 2.15f, uint32_t cooldownMs = 350);

// RGB LED power gate (GPIO38 HIGH before LED writes)
void hal_rgb_power_enable();

// Switches otadata back to factory BootHub partition if present and restarts.
bool hal_return_to_boothub();

// Serial screenshot capture (-DSCREENSHOT_DEBUG)
void hal_screenshot_dump();

HalStatus& hal_status();

// Scoped RAII lock for shared SPI bus
class ScopedSpiLock {
public:
    explicit ScopedSpiLock(int csPin, uint32_t timeoutMs = 2000)
        : cs_(csPin), locked_(hal_spi_acquire(csPin, timeoutMs)) {}
    ~ScopedSpiLock() {
        if (locked_) hal_spi_release(cs_);
    }
    bool acquired() const { return locked_; }
    ScopedSpiLock(const ScopedSpiLock&) = delete;
    ScopedSpiLock& operator=(const ScopedSpiLock&) = delete;
private:
    int cs_;
    bool locked_;
};

#endif  // CLICKDECK_NATIVE_TEST

}  // namespace clickdeck
