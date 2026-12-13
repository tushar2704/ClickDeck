# Contributing to ClickDeck

Thank you for considering contributing to **ClickDeck** — the open firmware suite and hardware companion ecosystem built specifically for the **M5Stack Cardputer-Adv (SKU: K132-Adv)**.

Whether you are reporting a bug, building a new Cardputer-Adv app, refining documentation, or sharing 3D-printable enclosures and accessories, every contribution helps grow the community.

---

## Table of Contents

- [Ways to Contribute](#ways-to-contribute)
- [Hardware & Engineering Standards](#hardware--engineering-standards)
- [Build & Memory Requirements](#build--memory-requirements)
- [Security & Clean-Room Hygiene](#security--clean-room-hygiene)
- [3D Enclosure & Asset Contributions](#3d-enclosure--asset-contributions)
- [Reporting Bugs](#reporting-bugs)
- [Pull Request Process](#pull-request-process)
- [Licensing Notice](#licensing-notice)

---

## Ways to Contribute

| Contribution Type | Description |
| :--- | :--- |
| **Bug Report** | Report hardware quirks, UI glitches, SPI/I2C contention, or crashes |
| **New App / Feature** | Build or enhance a Cardputer-Adv firmware app following `GEMINI.md` |
| **Documentation** | Improve keymaps, wiring notes, flashing guides, or READMEs |
| **3D Enclosures / Mods** | Share K132-Adv cases, EXT Cap-Bus covers, or printable accessories |

---

## Hardware & Engineering Standards

All firmware contributions must target the **M5Stack Cardputer-Adv (`K132-Adv`)** and adhere to [GEMINI.md](./GEMINI.md):

1. **Unified Cardputer-Adv APIs**: Use `M5Cardputer` (`>= 1.1.1`) and `M5Unified` (`>= 0.3.0`) so the **TCA8418** I2C keyboard (`0x34`, `SDA=G8`, `SCL=G9`, `INT=G11`), **ES8311** audio codec (`0x18`), and **BMI270** 6-axis IMU initialize reliably. Never use legacy 74HC138 GPIO matrix scanning.
2. **Shared SPI Mutex**: microSD (`CS=G12`) and the EXT 14-Pin Cap-Bus (`CS=G5`) share `SCK=G40`, `MOSI=G14`, and `MISO=G39`. Wrap all SPI transactions in a FreeRTOS mutex, pull inactive `CS` lines `HIGH`, and give SD initialization tasks at least `8192` bytes of stack.
3. **Zero-PSRAM Discipline**: Stamp-S3A (`ESP32-S3FN8`) has **0 MB PSRAM** (~320 KB usable runtime RAM). Never allocate contiguous heap buffers larger than `120 KB`, and deinitialize Wi-Fi before enabling BLE (and vice versa) unless heap headroom is explicitly verified.
4. **RGB LED Power Gate**: Always drive `GPIO38 HIGH` before writing RGB LED colors.
5. **ClickDeck UI System**:
   - Dark obsidian background (`#0B0F14`) with crisp amber/cyan accents on the `240x135` ST7789V2 IPS display
   - Top `16px` status bar (app title, battery bar, radio/SD/headphone indicators)
   - Bottom `14px` TCA8418 key-hint strip
6. **Global Quality-of-Life Features**:
   - **Charge-Safe Dim Mode** via `Fn+C` (`80 MHz` CPU, `5%` backlight)
   - Serial screenshot capture support gated behind `-DSCREENSHOT_DEBUG`
   - Cardputer-Adv native BMI270 motion or ES8311 audio feedback where appropriate

---

## Build & Memory Requirements

- **Environment**: Firmware must compile cleanly via PlatformIO with `pio run -e cardputer-adv` (`espressif32@6.7.0`, `esp32-s3-devkitc-1`, 8 MB Flash, `-DBOARD_HAS_PSRAM=0`).
- **Dual-Build Output**: Support emitting both an M5Launcher SD / `ota_0` app binary (`*_app.bin`) and a merged Web Serial binary (`*_merged.bin` at `0x0`).
- **Resource Budget**: Keep Flash usage under `3.2 MB` (for M5Launcher `ota_0` slot compatibility) and static RAM under `100 KB` (preserving `>= 200 KB` free runtime heap).
- **Testing**: Verify compilation locally and, whenever possible, test on physical Cardputer-Adv (`K132-Adv`) hardware before opening a PR.

---

## Security & Clean-Room Hygiene

- **No Secrets in Git**: Never commit Wi-Fi SSIDs/passwords, API keys, tokens, `.env` files, or `secrets.h`. Store runtime credentials in ESP32 NVS via on-device setup or USB serial provisioning.
- **Clean-Room Implementations**: Write application logic, UI layouts, state machines, and configuration schemas cleanly from official hardware/SDK documentation.
- **Third-Party Dependencies**: Any open-source protocol stack or library (e.g., `RadioLib`, `NimBLE`, `IRremoteESP8266`) must be declared in `platformio.ini` (`lib_deps`) and documented in `THIRD_PARTY_NOTICES.md` with its name, version, and SPDX license.

---

## 3D Enclosure & Asset Contributions

For Cardputer-Adv physical mods or UI asset packs, include:

- Printable `.stl` / `.3mf` files and editable `.step` sources (if applicable)
- Recommended print settings (material, layer height, infill, supports)
- Clear photos of the printed fit on a K132-Adv unit

---

## Reporting Bugs

When opening a GitHub Issue, please include:

1. Hardware revision (**M5Stack Cardputer-Adv / K132-Adv**) and any attached EXT Cap or Grove Port A modules
2. Firmware app/version and build method (M5Launcher SD `.bin`, Web Serial merged `.bin`, or PlatformIO source build)
3. Steps to reproduce, expected behavior, and actual behavior
4. Serial monitor logs (`115200` baud / USB CDC) or display photos if available

---

## Pull Request Process

1. **Fork** the repository and create a descriptive branch from `main` (e.g., `feat/ir-deck` or `fix/sd-spi-mutex`).
2. **Develop** following the Cardputer-Adv standards in `GEMINI.md`.
3. **Verify** clean compilation (`pio run -e cardputer-adv`) and confirm Flash `< 3.2 MB` / static RAM `< 100 KB`.
4. **Document** keymaps, NVS provisioning options, and hardware requirements in the app's `README.md`.
5. **Audit** your diff so no build outputs (`.pio/`, `dist/`, `*.bin`), `.env` files, or credentials are staged.
6. **Open a Pull Request** against `main` with a clear summary of changes and test evidence.

### PR Checklist

- [ ] Targets M5Stack Cardputer-Adv (`K132-Adv`) with TCA8418 + `M5Cardputer` unified APIs
- [ ] Shared SPI mutex & Zero-PSRAM constraints respected
- [ ] `pio run -e cardputer-adv` builds cleanly within Flash/RAM budgets
- [ ] No secrets, credentials, or compiled build binaries committed
- [ ] `README.md` / keymaps updated as needed

---

## Licensing Notice

By submitting a contribution to ClickDeck, you agree that your contribution will be governed by the repository's dual-license terms in [LICENSE](./LICENSE) (**GNU AGPL-3.0** for firmware source code and build scripts; **CC BY-NC-ND 4.0** for 3D models, UI assets, and media).

Questions or commercial inquiries? Open an Issue on GitHub or contact **Tushar Aggarwal (`tushar2704`)** at **tushar.inseec@gmail.com**.
