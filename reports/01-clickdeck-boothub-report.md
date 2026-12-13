# Project 01 Completion Report: ClickDeck BootHub

- **Project**: `01-clickdeck-boothub`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`clickdeck-boothub_app.bin`) | `1,216,880` bytes (`84.4%` of `factory`) | `< 1,441,792` bytes (`0x160000`) | PASS |
| Merged Binary (`clickdeck-boothub_merged.bin`) | `1,282,416` bytes (`0x0` Web Serial) | `<= 8 MB` Flash | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `61,304` bytes (`23,384` + `37,920`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `266,376` bytes (`260.1 KB`) | `>= 200 KB` | PASS |
| `esptool.py image_info` | 5 segments, Checksum `b3 (valid)`, SHA-256 valid | Valid ESP32-S3 image | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `clickdeck-boothub_app.bin`: `a83506d9425d94e9131b57965e56957f53e0ce6e24f3fb2078bf12a472eadf1e`
  - `clickdeck-boothub_merged.bin`: `7b1ec4f5d3613ccc8da85641e3ea3789f16520c3ee57ce4e3a352b3f5b47a700`

## Verification Summary

- **ClickDeckCore Native Tests**: Passed (`shared/ClickDeckCore/test/test_core.cpp`) — palette constants, TCA8418 `mapKeyAction`, and `NvsStore` mock.
- **BootHub Native Tests**: Passed (`apps/01-clickdeck-boothub/test/test_boothub.cpp`) — ESP32-S3 `0xE9` / `0x0009` header validation, `/apps/*.bin` traversal sanitization, constant-time SHA-256 hex check, and JSON OTA catalog parser.
- **PlatformIO Target Build**: `pio run -e cardputer-adv` succeeded cleanly with `M5Cardputer 1.1.1`, `M5Unified 0.3.1`, `QRCode 0.0.1`, and `ClickDeckCore 1.0.0`.

## Implemented Architecture

- **Protected Partition Table**: `partitions_boothub_8MB.csv` isolates BootHub in `factory` (`0x10000`) while flashing target apps exclusively to `ota_0` (`0x170000`).
- **Shared SPI Mutex**: microSD `/apps/*.bin` scan, upload, and OTA writes run under `ScopedSpiLock(kPinSdCs)` with `8192`-byte SD mount task stack.
- **Gzipped WebUI SoftAP**: `webui_html.h` (`1,374` bytes gzipped `PROGMEM`) served over SoftAP (`192.168.4.1`) with on-screen QR code.
- **Verified JSON OTA & Charge Mode**: `mbedtls_sha256` streaming verification + `80 MHz` / `5%` backlight Charge Mode.

## Manual Hardware Checklist (Requires Physical K132-Adv)
- [ ] Flash `dist/clickdeck-boothub_merged.bin` at `0x0` and verify `240x135` BootHub UI.
- [ ] Insert FAT32 microSD with `/apps/*.bin` and verify flashing to `ota_0` + `Fn+Esc` return to BootHub.
- [ ] Connect phone to `ClickDeck-BootHub` SoftAP, scan QR, upload `.bin` via WebUI.
- [ ] Provision Wi-Fi + JSON catalog URL via `[W]` and test `[O]` OTA download + SHA-256 verification.
- [ ] Test `[C]` Charge Mode and `[Fn+C]` Dim Mode.
