# ClickDeck BootHub — Firmware Specification (`01-clickdeck-boothub`)

## 1. Overview & Partition Architecture

**ClickDeck BootHub** is a protected-partition firmware manager for the **M5Stack Cardputer-Adv (K132-Adv)** (`ESP32-S3FN8`, `8 MB` Flash, **0 MB PSRAM**).

- **Protected Partition Layout (`partitions_boothub_8MB.csv`)**:
  - `nvs` (`0x9000`, `20 KB`) — Wi-Fi STA credentials, SoftAP passphrase, OTA catalog URL, brightness, last-booted app metadata
  - `otadata` (`0xe000`, `8 KB`) — active app boot selector (`factory` vs `ota_0`)
  - `factory` (`0x10000`, `1.4 MB` / `0x160000`) — **BootHub itself** (never overwritten by SD/OTA flashing)
  - `ota_0` (`0x170000`, `3.2 MB` / `0x320000`) — target application slot for `/apps/*.bin` and OTA payloads
  - `spiffs` (`0x490000`, `3.375 MB`) — reserved internal storage
- **Return-to-BootHub Mechanism**: Apps compiled with `ClickDeckCore` switch `otadata` back to `factory` on `Fn+Esc` (or `G0` held on boot) and restart.

## 2. 240x135 Wireframe Layout

```text
+--------------------------------------------------+ 0 px
| BootHub        [AP/STA] [SD] [HP] [85%][||||]    | 16 px Status Bar (#141B24)
+--------------------------------------------------+
| > 01-slateos.bin              1,120 KB   [BOOT]  |
|   02-pixelblade.bin             684 KB           |
|   03-cryptray-3d.bin            712 KB           |
|   04-partybox-ap.bin          1,410 KB           |
|   --------------------------------------------   |
|   Mode: SD Apps | SHA-256 verified before flash  | 105 px Viewport (#0B0F14)
+--------------------------------------------------+
| [Ent]Boot [U]WebUI [O]OTA [C]Chg [Fn+C]Dim       | 14 px Key-Hint Strip
+--------------------------------------------------+ 135 px
```

## 3. TCA8418 Keymap

| Key | Action |
| :--- | :--- |
| `Fn+;` / `Fn+.` (or `W`/`S`) | Move selection Up / Down |
| `Enter` | Validate image header (`0xE9`, ESP32-S3 chip ID) and flash to `ota_0` + boot |
| `U` | Toggle SoftAP (`ClickDeck-BootHub`) + gzipped WebUI uploader (`192.168.4.1`) |
| `O` | Connect NVS Wi-Fi STA and fetch verified JSON OTA catalog |
| `S` | Rescan microSD `/apps/*.bin` under `xSpiBusMutex` |
| `W` | On-device Wi-Fi STA / Catalog URL provisioning into NVS |
| `C` | Enter low-power Charge Mode (`80 MHz`, radios off, minimal battery screen) |
| `Fn+C` | Toggle global Charge-Safe Dim Mode (`80 MHz` + `5%` backlight) |
| `Fn+P` | Capture framebuffer over USB CDC (`-DSCREENSHOT_DEBUG`) |
| `M` | Mute/unmute ES8311 audio feedback |

## 4. FreeRTOS Task & Zero-PSRAM Memory Budget

| Resource | Allocation | Constraint Check |
| :--- | :--- | :--- |
| Static RAM (`.data + .bss`) | `~54 KB` (target `< 100 KB`) | Preserves `>= 200 KB` free heap on 320 KB SRAM |
| Largest contiguous heap buffer | `4 KB` OTA/SD stream chunk | Well below `120 KB` limit |
| `xSpiBusMutex` | Guards microSD `CS=G12` vs EXT `CS=G5` | Inactive `CS` forced `HIGH` |
| SD mount / index task stack | `8192 bytes` | Meets `>= 8192 B` `GEMINI.md` rule |
| Radio mutual exclusion | SoftAP stopped before STA OTA & vice versa; all radios stopped in Charge Mode | Zero BLE loaded |

## 5. State Machine

```text
BOOT_INIT --> SD_SCAN (xSpiBusMutex, 8KB task)
   |
   +--> LIST_SD_APPS --[Enter]--> VALIDATE_BIN --> FLASH_OTA0 --> SET_BOOT_OTA0 & RESTART
   |
   +--> SOFTAP_WEBUI (gzipped PROGMEM HTML, QR + URL, streams upload to /apps/*.bin or ota_0)
   |
   +--> STA_OTA_CATALOG (NVS Wi-Fi -> fetch JSON -> stream + mbedtls_sha256 -> /apps/*.bin)
   |
   +--> CHARGE_MODE (WiFi off, 80MHz CPU, 5% BL, wake on any TCA8418 key)
   |
   +--> WIFI_SETUP (on-device TCA8418 NVS editor, zero hardcoded secrets)
```
