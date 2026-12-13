# ⌨️ ClickDeck — The Ultimate M5Stack Cardputer-Adv Firmware Hub

[![License: AGPL v3](https://img.shields.io/badge/License-AGPL_v3-blue.svg)](https://www.gnu.org/licenses/agpl-3.0)
[![License: CC BY-NC-ND 4.0](https://img.shields.io/badge/Assets-CC_BY--NC--ND_4.0-lightgrey.svg)](https://creativecommons.org/licenses/by-nc-nd/4.0/)
[![Target: Cardputer-Adv](https://img.shields.io/badge/Hardware-M5Stack_Cardputer--Adv_(K132--Adv)-FF6F00.svg)](GEMINI.md)
[![ESP32-S3](https://img.shields.io/badge/SoC-ESP32--S3FN8_Zero_PSRAM-blue.svg)](https://www.espressif.com/)
[![PlatformIO](https://img.shields.io/badge/PlatformIO-Ready-orange.svg)](https://platformio.org/)
[![Clean Room](https://img.shields.io/badge/Code-100%25_Clean--Room-2EE59D.svg)](THIRD_PARTY_NOTICES.md)

> **The clean-room open-source firmware ecosystem engineered exclusively for the M5Stack Cardputer-Adv (`SKU: K132-Adv`) — featuring protected-partition BootHub, lightweight operating systems, a clean-room BASIC VM, 30–60 FPS Zero-PSRAM games, ESP-NOW duels, and a 12-game Wi-Fi PartyBox AP.**

---

### 📺 Watch the Tutorials & Custom Builds on YouTube
[![YouTube IamNotIntoTech](https://img.shields.io/badge/YouTube-@IamNotIntoTech-FF0000?style=for-the-badge&logo=youtube&logoColor=white)](https://youtube.com/@IamNotIntoTech)
[![YouTube Makerrdesigns](https://img.shields.io/badge/YouTube-@Makerrdesigns-FF0000?style=for-the-badge&logo=youtube&logoColor=white)](https://youtube.com/@Makerrdesigns)

> 🔔 **Subscribe to our YouTube channels for complete guides, hardware teardowns, and project walkthroughs:**
> - 🎬 **[@IamNotIntoTech](https://youtube.com/@IamNotIntoTech)** — Cardputer-Adv coding masterclasses, ESP32-S3 Zero-PSRAM deep dives, and live firmware demos.
> - 🖨️ **[@Makerrdesigns](https://youtube.com/@Makerrdesigns)** — 3D design, bespoke cyberdeck mods, EXT Cap-Bus accessories, and Fusion 360 tutorials.

---

### 💖 Support the Project & Unlock Secret VIP Projects!

[![Buy Me A Coffee IamNotIntoTech](https://img.shields.io/badge/Buy_Me_A_Coffee-Secret_Projects-FFDD00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=black)](https://buymeacoffee.com/iamnotintotech)
[![Patreon](https://img.shields.io/badge/Patreon-Support_%26_Unlock_VIP-F96854?style=for-the-badge&logo=patreon&logoColor=white)](https://www.patreon.com/cw/IamNotIntoTech)
[![Buy Me A Coffee Makerr](https://img.shields.io/badge/Buy_Me_A_Coffee-Makerr-FFDD00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=black)](https://buymeacoffee.com/makerr)
[![Ko-fi](https://img.shields.io/badge/Ko--fi-Support_Makerr-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://ko-fi.com/makerrdesigns)

> [!IMPORTANT]
> ### 🎁 Exclusive Secret Private Vault for Supporters & Donors
> Every public firmware in this repository is 100% open-source under GNU AGPL-3.0. If ClickDeck saves you hours of embedded debugging, **consider supporting us on Buy Me a Coffee, Patreon, or Ko-fi**:
> - 🔒 **Private Unreleased Firmwares & Experimental Tools**: Access work-in-progress RF/EXT-Cap tools and multi-tasking experiments.
> - 📐 **Editable 3D CAD / STEP Files**: Parametric accessories, EXT 14-Pin Cap shrouds, and desk stands.
> - 🚀 **Early Access Drops & Direct Creator Support**: Priority help with your Cardputer-Adv builds.

| Platform | Link | Supporter Benefits |
|---|---|---|
| ☕ **Buy Me a Coffee (@IamNotIntoTech)** | [**buymeacoffee.com/iamnotintotech**](https://buymeacoffee.com/iamnotintotech) | **Instant Secret Vault Access** + Firmware Support |
| 🧡 **Patreon (@IamNotIntoTech)** | [**patreon.com/cw/IamNotIntoTech**](https://www.patreon.com/cw/IamNotIntoTech) | Secret Private Projects, Early Builds & VIP Role |
| ☕ **Buy Me a Coffee (@Makerr)** | [**buymeacoffee.com/makerr**](https://buymeacoffee.com/makerr) | 3D CAD Files + Maker Build Support |
| ☕ **Ko-fi (@Makerrdesigns)** | [**ko-fi.com/makerrdesigns**](https://ko-fi.com/makerrdesigns) | Direct Support + Secret VIP Access |

---

## What is the M5Stack Cardputer-Adv (`K132-Adv`)?

The **M5Stack Cardputer-Adv (`SKU: K132-Adv`)** is a pocket-sized ESP32-S3 cyberdeck built around the **Stamp-S3A** (`ESP32-S3FN8`) with a full QWERTY keyboard, IPS display, audio codec, IMU, microSD slot, and 14-pin Cap-Bus expansion — **with zero external PSRAM**.

Unlike legacy Cardputer v1.0/v1.1 firmwares that fail on the Cardputer-Adv due to its upgraded **TCA8418** I2C keyboard, **ES8311** audio codec, and **BMI270** IMU, every single ClickDeck project is engineered natively for **Cardputer-Adv** hardware.

### Hardware Map (`K132-Adv`)

| Subsystem | Component / Interface | Pins / Details |
| :--- | :--- | :--- |
| **SoC & RAM** | Stamp-S3A (`ESP32-S3FN8`) | Dual-Core `240 MHz`, `8 MB` Flash, **0 MB PSRAM** (`~320 KB` runtime SRAM) |
| **Display** | ST7789V2 IPS `240x135` | `BL=G38`, `RST=G33`, `DC=G34`, `MOSI=G35`, `SCK=G36`, `CS=G37` |
| **Keyboard** | **TCA8418** I2C Controller | Addr `0x34` (`SDA=G8`, `SCL=G9`, `INT=G11`) — *never 74HC138* |
| **Audio** | **ES8311** Codec + NS4150B 1W Amp | Addr `0x18`, I2S (`BCLK=G41`, `LRCK=G43`, `OUT=G46`, `IN=G42`), 3.5mm jack |
| **IMU** | **BMI270** 6-Axis IMU | Internal I2C (`G8`/`G9`) via `M5.Imu` |
| **microSD** | FAT32 MBR (`<= 32 GB`) | `CS=G12`, `MOSI=G14`, `SCK=G40`, `MISO=G39` |
| **EXT 14-Pin Cap-Bus** | Shared SPI + I2C + UART | `RST=G3`, `INT=G4`, `CS=G5`, `BUSY=G6`, shares `SCK/MOSI/MISO` with SD |
| **Expansion & Power** | Grove Port A, IR TX, Battery, LED | Grove `G1`/`G2`, IR `G44`, Batt ADC `G10`, RGB Power Gate `G38` |

---

## 🌟 Why ClickDeck?

- 🛡️ **100% Clean-Room & K132-Adv Native**: Built from scratch around `M5Cardputer (>= 1.1.1)` and `M5Unified (>= 0.3.1)` so TCA8418, ES8311, and BMI270 initialize reliably every boot.
- 🔒 **Hardware-Safe Shared SPI Mutex**: microSD (`CS=G12`) and EXT Cap-Bus (`CS=G5`) share SPI pins `G40/G14/G39`. [`ClickDeckCore`](shared/ClickDeckCore/src/hal_adv.h) enforces a FreeRTOS `xSpiBusMutex`, pulls inactive `CS` lines `HIGH`, and runs SD mounts on `>= 8192`-byte tasks.
- 🧠 **Zero-PSRAM Discipline**: Every app is verified below `100 KB` static RAM (leaving `266–303 KB` free SRAM headroom), zero contiguous allocations `> 120 KB`, and smooth `240x105` 8-bit sprite rendering (`25.2 KB`).
- 📦 **Dual-Binary Packaging (`scripts/merge_bin.py`)**: Every `pio run -e cardputer-adv` emits **both**:
  - `dist/<slug>_app.bin` — M5Launcher / BootHub `ota_0`-compatible binary (`< 3.2 MB`)
  - `dist/<slug>_merged.bin` — Full `0x0` Web Serial / `esptool` image + `dist/SHA256SUMS`
- 🎨 **Unified Obsidian UI & QoL**: Crisp `#0B0F14` obsidian + amber/cyan design, `16px` status bar, `14px` key-hint strip, **`Fn+C` Charge-Safe Dim Mode** (`80 MHz` + `5%` backlight), **`-DSCREENSHOT_DEBUG`** serial capture (`Fn+P`), and NVS-only credentials (zero hardcoded secrets).

---

## ⚡ Quick Start: Build & Flash (Windows & macOS)

### Option 1: PlatformIO — One-Command Build & Flash (Recommended for Hardware Testing)

Works identically on **macOS** and **Windows**:

1. **Install PlatformIO** *(one-time setup)*:
   - **macOS (Terminal)**:
     ```bash
     brew install platformio
     ```
   - **Windows (PowerShell, with Python 3 installed — or install the PlatformIO IDE extension in VS Code)**:
     ```powershell
     pip install -U platformio
     ```
2. **Clone the repository**:
   ```bash
   git clone https://github.com/tushar2704/ClickDeck.git
   cd ClickDeck
   ```
3. **Connect your Cardputer-Adv via USB-C** and flash any project in one command:
   ```bash
   cd apps/01-clickdeck-boothub
   pio run -e cardputer-adv -t upload
   ```
   > 💡 **Bootloader Tip**: If your Cardputer-Adv isn't recognized in flash mode, hold the **`G0`** button while pressing **`RST`** (or while plugging in the USB-C cable), then run the upload command again.
4. **Open the USB-CDC Serial Monitor** (`115200` baud):
   ```bash
   pio device monitor -b 115200
   ```

---

### Option 2: ClickDeck BootHub + microSD `/apps/*.bin` (Flash Once, Run Everything!)

1. Flash **`apps/01-clickdeck-boothub`** once using Option 1 (or Option 3).
2. Copy any `apps/<project>/dist/*_app.bin` files onto a FAT32 microSD card inside `/apps/` — or upload `.bin` files wirelessly from your phone via BootHub's **`[U]` SoftAP WebUI** (`192.168.4.1`).
3. Insert the microSD into your Cardputer-Adv, select any app, and press **`Enter`** to flash it safely into `ota_0` (BootHub stays protected in `factory` at `0x10000`).
4. Press **`Fn + Esc`** inside any ClickDeck app to return to BootHub.

---

### Option 3: Browser Web Serial Flash (Zero Install)

1. Build `dist/<slug>_merged.bin` (or grab a release binary).
2. Open **Google Chrome** or **Microsoft Edge** at [**espressif.github.io/esptool-js**](https://espressif.github.io/esptool-js/).
3. Click **Connect**, select your Cardputer-Adv serial port, set Flash Address to **`0x0`**, choose `dist/<slug>_merged.bin`, and click **Program**.

---

## 🛠️ ClickDeck Firmware Suite (15 Verified Projects)

All 15 projects include a `SPEC.md`, clean-room `src/`, host-native unit tests, `pio run -e cardputer-adv` memory audits, and a detailed completion report in [`reports/`](reports/).

### 🚀 Launchers & Operating Systems

| # | Project | Description | RAM | App Size | Code | Report |
| :-: | :--- | :--- | :---: | :---: | :---: | :---: |
| **01** | **ClickDeck BootHub** | Protected `factory`-partition firmware manager booting `/apps/*.bin` to `ota_0`, gzipped SoftAP WebUI + QR, verified SHA-256 JSON OTA catalog, and `80 MHz` Charge Mode. | `61.3 KB` | `1.16 MB` | [Open](apps/01-clickdeck-boothub/) | [Report](reports/01-clickdeck-boothub-report.md) |
| **02** | **QuickBoot** | Ultra-fast text-list microSD `.bin` launcher with instant TCA8418 fuzzy-search filtering, NVS favorites, and 1-key / countdown boot-to-last-app. | `33.3 KB` | `593 KB` | [Open](apps/02-quickboot/) | [Report](reports/02-quickboot-report.md) |
| **03** | **SlateOS** | Single-image lightweight OS with persistent status bar, 5 NVS themes, modular `ISlateApp` registry (`Notes`, `Calc`, `Files`, `Clipbrd`, `Timer`, `Settings`), 4 KB clipboard, and low-RAM Wi-Fi auto-reconnect. | `55.0 KB` | `1.01 MB` | [Open](apps/03-slateos/) | [Report](reports/03-slateos-report.md) |
| **06** | **OmniDesk OS** | Dual-interface OS pairing a `240x135` native launcher with a PIN-authenticated SoftAP browser workstation from SD `/www/`, file transfer, note sync, telemetry & offline `/kb/` keyword-vector Q&A. | `51.6 KB` | `1.04 MB` | [Open](apps/06-omnidesk-os/) | [Report](reports/06-omnidesk-os-report.md) |

### 💻 Shells, Scripting & Micro-OS

| # | Project | Description | RAM | App Size | Code | Report |
| :-: | :--- | :--- | :---: | :---: | :---: | :---: |
| **04** | **KernelLite** | Clean-room modular micro-OS mirrored over `240x135` LCD and USB-CDC serial with FAT32 VFS navigation (`ls`, `cd`, `cat`, `cp`, `mv`, `df`), `$VAR` env vars, batch scripts, and `diag` hardware probe. | `30.2 KB` | `593 KB` | [Open](apps/04-kernellite/) | [Report](reports/04-kernellite-report.md) |
| **05** | **RetroDOS + AdvBASIC** | DOS command shell + clean-room BASIC VM with `PLOT`/`LINE`/`RECT`/`CIRCLE`/`TEXT`, ES8311 `SOUND`/`PLAY`, BMI270 `IMU()`, Grove `GROVE_READ()`, and SD `.BAS` `SAVE`/`LOAD`. | `43.1 KB` | `624 KB` | [Open](apps/05-retrodos-advbasic/) | [Report](reports/05-retrodos-advbasic-report.md) |

### 🎮 Zero-PSRAM Arcade & 3D Games

| # | Project | Description | RAM | App Size | Code | Report |
| :-: | :--- | :--- | :---: | :---: | :---: | :---: |
| **07** | **PixelBlade** | 60 FPS top-down pixel dungeon crawler with seeded procedural rooms, smooth `240x105` scrolling, **BMI270 shake-to-parry**, ES8311 synth SFX, and NVS top-5 high scores. | `25.6 KB` | `567 KB` | [Open](apps/07-pixelblade/) | [Report](reports/07-pixelblade-report.md) |
| **08** | **NeonHorizon** | 30+ FPS pseudo-3D OutRun-style horizon racer with **BMI270 tilt** + keyboard steering, dynamic road curvature, ES8311 RPM synth engine, and SD ghost-lap persistence. | `29.6 KB` | `593 KB` | [Open](apps/08-neonhorizon/) | [Report](reports/08-neonhorizon-report.md) |
| **09** | **ViperFlux** | Arcade Snake featuring Classic, Portal wormholes, and **BMI270 Gravity-Tilt** modes, local 2-player **ESP-NOW** head-to-head play, ES8311 SFX, and NVS leaderboards. | `49.4 KB` | `970 KB` | [Open](apps/09-viperflux/) | [Report](reports/09-viperflux-report.md) |
| **10** | **CryptRay 3D** | Clean-room fixed-point `Q16.16` 3D raycasting FPS (`30+ FPS`, zero PSRAM) with textured walls, mini-map overlay, optional **BMI270 gyro look**, ES8311 SFX, and SD `.cmap` levels. | `25.0 KB` | `592 KB` | [Open](apps/10-cryptray-3d/) | [Report](reports/10-cryptray-3d-report.md) |
| **12** | **MicroArcade 6-in-1** | 6-game cartridge: Falling Blocks, Paddle Bounce, Brick Breaker (BMI270 tilt), Gravity Flyer, 2048 Merge, and Vector Asteroids with shared ES8311 SFX and NVS high scores. | `25.4 KB` | `574 KB` | [Open](apps/12-microarcade-6in1/) | [Report](reports/12-microarcade-6in1-report.md) |
| **16** | **DeepCore Miner** | 2D subterranean digging & upgrade adventure with procedural ore biomes, dynamic torch-radius lighting, surface shop, **BMI270 shake-to-detonate**, and 3 SD save slots. | `26.0 KB` | `593 KB` | [Open](apps/16-deepcore-miner/) | [Report](reports/16-deepcore-miner-report.md) |

### 🧠 Pocket Utilities & Offline Multiplayer Host

| # | Project | Description | RAM | App Size | Code | Report |
| :-: | :--- | :--- | :---: | :---: | :---: | :---: |
| **14** | **BrainSprint** | Fast-paced mental math & programmer hex/bitwise trainer with Sprint (`60s`), Zen, and Programmer modes, adaptive tier scaling, ES8311 streak chimes, and NVS accuracy analytics. | `24.4 KB` | `559 KB` | [Open](apps/14-brainsprint/) | [Report](reports/14-brainsprint-report.md) |
| **15** | **NanoPet ADV** | Original virtual pocket pet with RTC/NVS sleep persistence, **BMI270 step-counter rewards**, ES8311 retro alert chimes, and microSD JSON backups. | `24.4 KB` | `590 KB` | [Open](apps/15-nanopet-adv/) | [Report](reports/15-nanopet-adv-report.md) |
| **17** | **PartyBox AP** | Offline SoftAP (`ClickDeck-Party`) + captive portal serving **12 mobile browser party games** (Trivia, Reaction Duel, Drawing, Word Scramble, Connect 4, Chess, Pong, TTT, Memory, RPS, Hot Potato, Color Tap) with on-screen QR join code & SD trivia packs. | `52.9 KB` | `1.05 MB` | [Open](apps/17-partybox-ap/) | [Report](reports/17-partybox-ap-report.md) |

---

## ⌨️ Global Keybindings (`ClickDeckCore`)

| Shortcut | Action |
| :--- | :--- |
| **`Fn + C`** | **Charge-Safe Dim Mode** — throttles CPU to `80 MHz` and dims backlight to `5%` |
| **`Fn + P`** | **Serial Screenshot Capture** — streams RGB565 scanlines over USB-CDC (`-DSCREENSHOT_DEBUG`) |
| **`Fn + Esc`** | **Return to BootHub** — resets `otadata` back to protected `factory` BootHub partition |

---

## 📂 Repository Layout

```text
ClickDeck/
├── GEMINI.md                   # Cardputer-Adv (K132-Adv) hardware & firmware standard
├── shared/ClickDeckCore/       # Unified HAL, FreeRTOS SPI mutex, UI theme, NVS & key nav
├── scripts/merge_bin.py        # Post-build dual-binary packager & Flash/RAM budget auditor
├── apps/01..17/                # Self-contained PlatformIO projects (SPEC.md, src/, test/, README.md)
├── reports/                    # Per-project build audits, SHA256SUMS & native test reports
├── THIRD_PARTY_NOTICES.md      # Open-source SDKs & SPDX licenses
├── CONTRIBUTING.md             # Cardputer-Adv contribution & clean-room guidelines
├── CODE_OF_CONDUCT.md          # Community Code of Conduct
└── LICENSE                     # Dual License (GNU AGPL-3.0 + CC BY-NC-ND 4.0 + Commercial)
```

---

## 🤝 Contributing

We welcome clean-room contributions from the Cardputer-Adv community — new apps, bug fixes, keymap improvements, and 3D-printable enclosures/Cap-Bus mods!
- Read [CONTRIBUTING.md](CONTRIBUTING.md) and [GEMINI.md](GEMINI.md) before submitting a PR.
- Never commit Wi-Fi credentials, API keys, or `secrets.h` — use ESP32 NVS runtime provisioning.
- Review our [Code of Conduct](CODE_OF_CONDUCT.md) and [Third-Party Notices](THIRD_PARTY_NOTICES.md).

---

## 📜 Dual License

- 💻 **Source Code**: [GNU Affero General Public License v3.0 (AGPL-3.0)](https://www.gnu.org/licenses/agpl-3.0)
- 🎨 **3D Models, UI Assets, Graphics & Media**: [Creative Commons Attribution-NonCommercial-NoDerivatives 4.0 (CC BY-NC-ND 4.0)](https://creativecommons.org/licenses/by-nc-nd/4.0/)
- 💼 **Commercial Licensing**: Required for commercial manufacturing, pre-flashed hardware sales, or proprietary distribution. Contact `tushar.inseec@gmail.com` or support via [GitHub Sponsors](https://github.com/sponsors/tushar2704). See [LICENSE](LICENSE) for full terms.

---

<p align="center">
  <b>Built with ⌨️ by <a href="https://github.com/tushar2704">Tushar Aggarwal (@tushar2704)</a></b><br>
  <a href="https://youtube.com/@IamNotIntoTech">IamNotIntoTech</a> &bull; <a href="https://youtube.com/@Makerrdesigns">Makerrdesigns</a>
</p>
