# SlateOS — Firmware Specification (`03-slateos`)

## 1. Overview
**SlateOS** is a single-image lightweight OS for **M5Stack Cardputer-Adv (K132-Adv)** featuring:
- Persistent `16px` status bar + `14px` bottom key-hint strip
- **5 NVS Themes** (`Obsidian Amber`, `Nordic Cyan`, `Phosphor CRT`, `Solar Crimson`, `Paper Slate`)
- **Modular C++ `ISlateApp` Registry** (`Notes`, `Calculator`, `File Explorer`, `Clipboard`, `Timer`, `Settings`)
- **Shared 4 KB Clipboard** accessible across applets
- **Low-RAM Background Wi-Fi Auto-Reconnect** with exponential backoff (`15s -> 30s -> 60s`) gated on heap headroom `>= 110 KB`

## 2. 240x135 Wireframe
```text
+--------------------------------------------------+ 0 px
| SlateOS   [WF] [CLIP] [SD] [85%][||||]           | 16 px Status Bar
+--------------------------------------------------+
| [1] Notes           [2] Calculator               |
| [3] File Explorer   [4] Clipboard                |
| [5] Timer           [6] Settings / Themes        |
|                                                  |
| Theme: Obsidian Amber | Heap: 248 KB free        |
+--------------------------------------------------+ 121 px
| [1-6]Open [Fn+H]Home [Fn+T]Theme [Fn+C]Dim       | 14 px Key-Hint Strip
+--------------------------------------------------+ 135 px
```

## 3. FreeRTOS & Zero-PSRAM Budget
- Static RAM `< 70 KB`; `>= 200 KB` free heap; zero allocations `> 16 KB`
- SD File Explorer uses `ScopedSpiLock(kPinSdCs)` & `hal_sd_mount()` (`8192 B` task)
- Wi-Fi auto-reconnect never enables BLE simultaneously
