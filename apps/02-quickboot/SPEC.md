# QuickBoot — Firmware Specification (`02-quickboot`)

## 1. Overview
**QuickBoot** is a minimalist, instant-startup microSD `.bin` launcher for Cardputer-Adv (`K132-Adv`) featuring:
- Instant subsequence fuzzy-search filtering over `/apps/*.bin` via TCA8418
- NVS-persisted favorites (FNV-1a 32-bit filename hashes) sorted above non-favorites
- Configurable boot-to-last-app countdown (`3s` default) with 1-key instant boot (`1` or `Enter`) or any-key cancel

## 2. 240x135 Wireframe
```text
+--------------------------------------------------+ 0 px
| QuickBoot              [SD] [88%][||||]          | 16 px Status Bar
+--------------------------------------------------+
| > slate_                      Auto-boot in 2s    |
| * 01-slateos.bin                        1120 KB  |
| * 02-slate_notes.bin                     412 KB  |
|   03-pixelblade.bin                      684 KB  |
|   04-cryptray-3d.bin                     712 KB  |
+--------------------------------------------------+ 121 px
| [Type]Filter [Ent]Boot [Tab]Fav [1]Last [Fn+C]   | 14 px Key-Hint Strip
+--------------------------------------------------+ 135 px
```

## 3. FreeRTOS & Zero-PSRAM Budget
- Static RAM: `< 45 KB` (128 fixed `AppItem` entries = `~7 KB`, zero dynamic allocations in loop)
- SD init under `ScopedSpiLock(kPinSdCs)` on `8192 B` task (`hal_sd_mount`)
- Zero Wi-Fi/BLE overhead; flashes target `.bin` to `ota_0` (`4 KB` stream buffer)
