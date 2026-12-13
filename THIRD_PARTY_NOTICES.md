# Third-Party Notices

All original application logic, UI themes, state machines, graphics primitives, interpreters, and firmware code in **ClickDeck** are original clean-room implementations authored by Tushar Aggarwal (`tushar2704`) under the terms of [LICENSE](./LICENSE).

Per ClickDeck's Clean-Room Implementation Policy, the following open-source SDKs and libraries are declared via `lib_deps` in project `platformio.ini` files:

| Dependency | Version | Repository / Source | SPDX License | Purpose |
| :--- | :--- | :--- | :--- | :--- |
| `espressif/arduino-esp32` (`framework-arduinoespressif32` via `espressif32@6.7.0`) | `2.0.17` (`3.20017.x`) | <https://github.com/espressif/arduino-esp32> | `LGPL-2.1-or-later` / `Apache-2.0` | ESP32-S3 Arduino Core, Wi-Fi, ESP-NOW, HTTP, OTA, SD, Preferences |
| `m5stack/M5Cardputer` | `>=1.1.1` | <https://github.com/m5stack/M5Cardputer> | `MIT` | Unified Cardputer-Adv HAL (TCA8418 keyboard, ST7789V2, Speaker/Mic, IMU) |
| `m5stack/M5Unified` | `>=0.3.1` | <https://github.com/m5stack/M5Unified> | `MIT` | Unified M5Stack hardware drivers (ES8311, BMI270, Power ADC) |
| `m5stack/M5GFX` | transitive (`M5Unified`) | <https://github.com/m5stack/M5GFX> | `MIT` | Display & offscreen `M5Canvas` sprite rendering for ST7789V2 |
| `ricmoo/QRCode` *(when used in PartyBox AP / BootHub)* | `0.0.1` | <https://github.com/ricmoo/QRCode> | `MIT` | Compact QR code matrix generator for on-screen SoftAP join codes |

*(This file is updated whenever any additional open-source dependency is added to `lib_deps`.)*
