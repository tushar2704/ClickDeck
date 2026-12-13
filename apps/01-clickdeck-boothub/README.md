# ClickDeck BootHub

Protected-partition firmware manager for **M5Stack Cardputer-Adv (K132-Adv)** (`ESP32-S3FN8`, 8 MB Flash, Zero PSRAM).

## Features
- **Protected `factory` Partition (`0x10000`, `1.4 MB`)**: Flashing `/apps/*.bin` writes exclusively to `ota_0` (`0x170000`, `3.2 MB`), keeping BootHub intact.
- **microSD Launcher**: Scans `/apps/*.bin` under FreeRTOS `xSpiBusMutex` (`8192 B` SD init task), verifies ESP32-S3 image headers (`0xE9`, `chip_id=0x0009`), and streams to `ota_0`.
- **Phone WebUI Uploader**: On-demand SoftAP (`ClickDeck-BootHub`) with on-screen QR code serving a gzipped PROGMEM WebUI (`192.168.4.1`).
- **Verified JSON OTA Catalog**: Fetches catalog JSON over NVS-provisioned Wi-Fi STA and verifies `mbedtls_sha256` digests before saving.
- **Charge Mode (`C`) & Dim Mode (`Fn+C`)**: Cuts radios, drops CPU to `80 MHz`, and dims backlight to `5%`.

## Keymap
- `Fn+;` / `Fn+.` or `W`/`S`: Navigate app list
- `Enter`: Validate & boot selected `.bin`
- `U`: Start SoftAP + WebUI uploader
- `O`: Fetch JSON OTA catalog
- `W`: Provision Wi-Fi SSID / Password / Catalog URL into NVS
- `C`: Low-power Charge Mode (`Fn+C` toggles global Dim Mode)
- `Fn+P`: Serial screenshot capture (`-DSCREENSHOT_DEBUG`)
- `M`: Mute/unmute ES8311 audio

## Build & Flash
```bash
cd apps/01-clickdeck-boothub
pio test -e native
pio run -e cardputer-adv
# Flash merged image at 0x0 via esptool / Web Serial:
# dist/clickdeck-boothub_merged.bin
```
