# ClickDeck

**Clean-room open-source firmware suite for the M5Stack Cardputer-Adv (`SKU: K132-Adv`)** — built from scratch for the `ESP32-S3FN8` (`240 MHz`, `8 MB` Flash, **0 MB PSRAM**), TCA8418 I2C keyboard, ES8311 audio codec, BMI270 6-axis IMU, and `240x135` ST7789V2 IPS display.

---

## Table of Contents

- [Hardware Target (`K132-Adv`)](#hardware-target-k132-adv)
- [Firmware Catalog (15 Apps)](#firmware-catalog-15-apps)
- [Quick Start: Build & Flash](#quick-start-build--flash)
  - [Option 1: PlatformIO (macOS & Windows — Recommended for Developers)](#option-1-platformio-macos--windows--recommended-for-developers)
  - [Option 2: BootHub + microSD `/apps/*.bin` (Flash Once, Run Everything)](#option-2-boothub--microsd-appsbin-flash-once-run-everything)
  - [Option 3: Web Serial Browser Flash (Zero Install)](#option-3-web-serial-browser-flash-zero-install)
- [Global Controls & Quality-of-Life Features](#global-controls--quality-of-life-features)
- [Architecture & Repository Layout](#architecture--repository-layout)
- [Contributing, Clean-Room Policy & License](#contributing-clean-room-policy--license)

---

## Hardware Target (`K132-Adv`)

| Subsystem | Specification |
| :--- | :--- |
| **SoC / Memory** | Stamp-S3A (`ESP32-S3FN8`), Dual-Core `240 MHz`, `8 MB` Flash, **Zero PSRAM** (`~320 KB` runtime SRAM) |
| **Display** | ST7789V2 IPS `240x135` (`BL=G38`, `RST=G33`, `DC=G34`, `MOSI=G35`, `SCK=G36`, `CS=G37`) |
| **Keyboard** | **TCA8418** I2C controller (`0x34` on `SDA=G8`, `SCL=G9`, `INT=G11`) |
| **Audio** | **ES8311** codec (`0x18`), NS4150B 1W speaker, MEMS mic, 3.5mm jack auto-mute |
| **IMU** | **BMI270** 6-axis IMU (`M5.Imu`) |
| **Shared SPI Bus** | microSD (`CS=G12`) + EXT 14-Pin Cap (`CS=G5`) sharing `SCK=G40`, `MOSI=G14`, `MISO=G39` (FreeRTOS mutex guarded) |
| **Expansion & Power** | Grove Port A (`G1`/`G2`), IR TX (`G44`), Battery ADC (`G10`), RGB LED Gate (`G38`) |

---

## Firmware Catalog (15 Apps)

Every app shares [ClickDeckCore](file:///Users/tushar/Desktop/ClickDeck/shared/ClickDeckCore/src/ClickDeckCore.h), compiles cleanly via `pio run -e cardputer-adv`, passes host-native unit tests, and outputs both `dist/<slug>_app.bin` (M5Launcher / BootHub `ota_0` compatible) and `dist/<slug>_merged.bin` (`0x0` Web Serial image).

| # | App | Description | Folder | Report |
| :-: | :--- | :--- | :--- | :--- |
| **01** | **ClickDeck BootHub** | Protected `factory`-partition (`0x10000`) firmware manager booting `/apps/*.bin` to `ota_0`, gzipped SoftAP WebUI uploader, SHA-256 JSON OTA catalog, Charge Mode | [`apps/01-clickdeck-boothub`](apps/01-clickdeck-boothub) | [Report](reports/01-clickdeck-boothub-report.md) |
| **02** | **QuickBoot** | Minimalist microSD `.bin` launcher with instant TCA8418 fuzzy-search filtering, NVS favorites, and 1-key / countdown last-app boot | [`apps/02-quickboot`](apps/02-quickboot) | [Report](reports/02-quickboot-report.md) |
| **03** | **SlateOS** | Single-image lightweight OS with 5 NVS themes, modular `ISlateApp` registry (`Notes`, `Calc`, `Files`, `Clipbrd`, `Timer`, `Settings`), 4 KB clipboard, and low-RAM Wi-Fi auto-reconnect | [`apps/03-slateos`](apps/03-slateos) | [Report](reports/03-slateos-report.md) |
| **04** | **KernelLite** | Dual-I/O command shell (`240x135` LCD + USB-CDC serial) with FAT32 VFS navigation, `$VAR` env vars, batch scripts, and `diag` hardware probe | [`apps/04-kernellite`](apps/04-kernellite) | [Report](reports/04-kernellite-report.md) |
| **05** | **RetroDOS + AdvBASIC** | DOS shell + clean-room BASIC VM with `PLOT`/`LINE`/`RECT`/`CIRCLE`, ES8311 `PLAY`, `IMU()`, `GROVE_READ()`, and SD `.BAS` persistence | [`apps/05-retrodos-advbasic`](apps/05-retrodos-advbasic) | [Report](reports/05-retrodos-advbasic-report.md) |
| **06** | **OmniDesk OS** | Native `240x135` launcher + PIN-authenticated SoftAP workstation from SD `/www/` with file transfer, note sync, telemetry, and offline `/kb/` keyword-vector Q&A | [`apps/06-omnidesk-os`](apps/06-omnidesk-os) | [Report](reports/06-omnidesk-os-report.md) |
| **07** | **PixelBlade** | 60 FPS top-down dungeon crawler with seeded rooms, `240x105` 8-bit sprite scroll, BMI270 shake-to-parry, ES8311 SFX, and NVS high scores | [`apps/07-pixelblade`](apps/07-pixelblade) | [Report](reports/07-pixelblade-report.md) |
| **08** | **NeonHorizon** | 30+ FPS pseudo-3D horizon racer with BMI270 tilt + keyboard steering, dynamic curves, ES8311 RPM synth, and SD ghost-lap persistence | [`apps/08-neonhorizon`](apps/08-neonhorizon) | [Report](reports/08-neonhorizon-report.md) |
| **09** | **ViperFlux** | Arcade Snake with Classic, Portal, and BMI270 Gravity-Tilt modes, local 2-player ESP-NOW duel, ES8311 SFX, and NVS leaderboards | [`apps/09-viperflux`](apps/09-viperflux) | [Report](reports/09-viperflux-report.md) |
| **10** | **CryptRay 3D** | Fixed-point `Q16.16` 3D raycasting FPS (`30+ FPS`, zero PSRAM) with textured walls, mini-map, optional BMI270 gyro look, and SD `.cmap` levels | [`apps/10-cryptray-3d`](apps/10-cryptray-3d) | [Report](reports/10-cryptray-3d-report.md) |
| **12** | **MicroArcade 6-in-1** | 6-game cartridge: Falling Blocks, Paddle Bounce, Brick Breaker (BMI270 tilt), Gravity Flyer, 2048 Merge, Vector Asteroids | [`apps/12-microarcade-6in1`](apps/12-microarcade-6in1) | [Report](reports/12-microarcade-6in1-report.md) |
| **14** | **BrainSprint** | Adaptive mental math & programmer hex/bitwise trainer with Sprint/Zen/Programmer modes, ES8311 streak cues, and NVS accuracy analytics | [`apps/14-brainsprint`](apps/14-brainsprint) | [Report](reports/14-brainsprint-report.md) |
| **15** | **NanoPet ADV** | Virtual pocket pet with RTC/NVS sleep persistence, BMI270 step-counter rewards, ES8311 alert chimes, and microSD JSON backups | [`apps/15-nanopet-adv`](apps/15-nanopet-adv) | [Report](reports/15-nanopet-adv-report.md) |
| **16** | **DeepCore Miner** | 2D subterranean digging & upgrade adventure with procedural ore biomes, dynamic torch lighting, BMI270 shake-to-detonate, and SD save slots | [`apps/16-deepcore-miner`](apps/16-deepcore-miner) | [Report](reports/16-deepcore-miner-report.md) |
| **17** | **PartyBox AP** | Offline SoftAP + captive portal serving 12 mobile browser party games with on-screen QR join code, SD trivia packs, and ES8311 SFX | [`apps/17-partybox-ap`](apps/17-partybox-ap) | [Report](reports/17-partybox-ap-report.md) |

---

## Quick Start: Build & Flash

### Option 1: PlatformIO (macOS & Windows — Recommended for Developers)

1. **Install PlatformIO CLI** (or install the **PlatformIO IDE** extension in VS Code):
   - **macOS (Terminal)**:
     ```bash
     brew install platformio
     ```
   - **Windows (PowerShell, Python 3 required)**:
     ```powershell
     pip install -U platformio
     ```
2. **Clone this repository**:
   ```bash
   git clone https://github.com/tushar2704/ClickDeck.git
   cd ClickDeck
   ```
3. **Connect your Cardputer-Adv via USB-C**, then build and flash any app in one command:
   ```bash
   cd apps/01-clickdeck-boothub
   pio run -e cardputer-adv -t upload
   ```
   *(If the board isn't in download mode, hold the `G0` button while pressing `RST` or plugging in the USB-C cable.)*
4. **Open USB-CDC Serial Monitor** (`115200` baud):
   ```bash
   pio device monitor -b 115200
   ```

> [!TIP]
> Building any app with `pio run -e cardputer-adv` automatically runs [scripts/merge_bin.py](scripts/merge_bin.py), verifying Flash & Static RAM limits and generating `dist/<slug>_app.bin`, `dist/<slug>_merged.bin`, and `dist/SHA256SUMS`.

---

### Option 2: BootHub + microSD `/apps/*.bin` (Flash Once, Run Everything)

1. Flash **`apps/01-clickdeck-boothub`** once using Option 1 (or Option 3).
2. Format a microSD card (`<= 32 GB`, FAT32 MBR) and copy any `dist/*_app.bin` files into `/apps/` (or upload them wirelessly from your phone via BootHub's `[U]` SoftAP WebUI).
3. Insert the microSD into your Cardputer-Adv, select an app, and press `Enter` to boot it.
4. Press **`Fn+Esc`** inside any ClickDeck app to return to BootHub.

---

### Option 3: Web Serial Browser Flash (Zero Install)

1. Obtain `dist/<slug>_merged.bin` (built locally or from releases).
2. Open **Chrome or Edge** at <https://espressif.github.io/esptool-js/>.
3. Click **Connect**, select your Cardputer-Adv serial port, set Flash Address to **`0x0`**, select `<slug>_merged.bin`, and click **Program**.

---

## Global Controls & Quality-of-Life Features

Available across all ClickDeck apps via `ClickDeckCore`:

| Shortcut | Function |
| :--- | :--- |
| `Fn + C` | **Charge-Safe Dim Mode** — drops CPU to `80 MHz` and display backlight to `5%` |
| `Fn + P` | **Serial Screenshot Capture** — streams RGB565 scanlines over USB-CDC (`-DSCREENSHOT_DEBUG`) |
| `Fn + Esc` | **Return to BootHub** — switches `otadata` back to `factory` partition when BootHub is installed |

---

## Architecture & Repository Layout

```text
ClickDeck/
├── GEMINI.md                  # Cardputer-Adv (K132-Adv) hardware & firmware standard
├── shared/ClickDeckCore/      # Unified HAL, FreeRTOS SPI mutex, UI theme, NVS, keyboard nav
├── scripts/merge_bin.py       # Post-build dual-binary packager & Flash/RAM auditor
├── apps/01..17/               # Self-contained PlatformIO projects (SPEC.md, src/, test/, README.md)
├── reports/                   # Per-project build, memory audit & test verification reports
├── THIRD_PARTY_NOTICES.md     # Open-source dependency & SPDX license ledger
├── CONTRIBUTING.md            # Contributor workflow & Cardputer-Adv standards
├── CODE_OF_CONDUCT.md         # Community Code of Conduct
└── LICENSE                    # Dual License (GNU AGPL-3.0 + CC BY-NC-ND 4.0 + Commercial)
```

---

## Contributing, Clean-Room Policy & License

- **Contributing**: See [CONTRIBUTING.md](CONTRIBUTING.md) and [GEMINI.md](GEMINI.md). Never commit Wi-Fi passwords, API keys, or `secrets.h` — store runtime credentials in ESP32 NVS.
- **Code of Conduct**: See [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md).
- **License**: Distributed under a **Dual-License Model** in [LICENSE](LICENSE) — **GNU AGPL-3.0** for firmware source code and build scripts, **CC BY-NC-ND 4.0** for 3D models/assets/media, with Commercial Licensing available via `tushar.inseec@gmail.com`.

**Author**: Tushar Aggarwal ([`@tushar2704`](https://github.com/tushar2704)) · `tushar.inseec@gmail.com`
