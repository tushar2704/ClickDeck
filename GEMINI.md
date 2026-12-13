# ClickDeck Cardputer-Adv Engineering Standard

## Target Hardware: M5Stack Cardputer-Adv (SKU: K132-Adv)
- SoC: Stamp-S3A (ESP32-S3FN8), Dual-Core 240 MHz, 8 MB Flash, ZERO PSRAM (~320 KB usable runtime RAM).
- Display: ST7789V2 IPS 240x135 (BL=G38, RST=G33, DC=G34, MOSI=G35, SCK=G36, CS=G37).
- Keyboard: TCA8418 I2C controller (addr 0x34 on SDA=G8, SCL=G9, INT=G11). NEVER use legacy 74HC138 GPIO matrix scanning.
- Audio: ES8311 codec (addr 0x18 on G8/G9), NS4150B 1W amp, 1W speaker, 65 dB SNR MEMS mic, 3.5mm jack (auto-mutes speaker). I2S: BCLK=G41, LRCK=G43, OUT=G46, IN=G42.
- IMU: BMI270 6-axis IMU on internal I2C (G8/G9). Use M5Cardputer.Imu API.
- microSD: SPI CS=G12, MOSI=G14, SCK=G40, MISO=G39 (FAT32 MBR <=32GB recommended).
- EXT 14-Pin Cap-Bus: RST=G3, INT=G4, CS=G5, BUSY=G6, SDA=G8, SCL=G9, TX=G13, MOSI=G14, RX=G15, MISO=G39, SCK=G40.
- Grove Port A: G1 (SCL/White), G2 (SDA/Yellow), 5V (SW2 switched), GND.
- IR TX: GPIO44. Battery ADC: GPIO10 (hardware cannot report charging status/current).
- RGB LED Power Gate: Set GPIO38 HIGH before writing RGB LED colors.

## Mandatory Firmware Rules
1. Use M5Cardputer (>=1.1.1) and M5Unified (>=0.3.0) unified APIs so TCA8418, ES8311, and BMI270 initialize reliably.
2. SHARED SPI MUTEX: microSD (CS=G12) and EXT Caps (CS=G5) share SCK/MOSI/MISO. Wrap all SPI access in a FreeRTOS mutex, pull inactive CS HIGH, and give SD init tasks >=8192 bytes stack.
3. ZERO-PSRAM DISCIPLINE: Never allocate >120 KB contiguous heap buffers. Deinit Wi-Fi before enabling BLE (and vice versa) unless heap headroom is explicitly verified.
4. DUAL-BUILD OUTPUT: Compile cleanly with PlatformIO (pio run -e cardputer-adv) emitting both an M5Launcher SD app binary (app-only / 0x170000 layout) and a merged Web Serial binary (0x0).
5. CLICKDECK UI SYSTEM: Dark obsidian background (#0B0F14), crisp amber/cyan accents, top 16px status bar (title, battery bar, radio/SD/headphone icons), bottom 14px key-hint strip, and NVS-stored settings (never commit secrets).
6. GLOBAL QUALITY-OF-LIFE: Every app includes (a) Charge-Safe Dim Mode (80 MHz CPU, 5% backlight via Fn+C), (b) Serial screenshot capture flag (-DSCREENSHOT_DEBUG) for YouTube B-roll, and (c) ADV-native BMI270 or ES8311 feedback where appropriate.