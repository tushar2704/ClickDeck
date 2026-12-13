# Project 02 Completion Report: QuickBoot

- **Project**: `02-quickboot`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`quickboot_app.bin`) | `607,552` bytes (`18.2%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Merged Binary (`quickboot_merged.bin`) | `673,088` bytes (`0x0` Web Serial) | `<= 8 MB` Flash | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `33,344` bytes (`14,744` + `18,600`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `294,336` bytes (`287.4 KB`) | `>= 200 KB` | PASS |
| `esptool.py image_info` | 5 segments, Checksum `d1 (valid)`, SHA-256 valid | Valid ESP32-S3 image | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `quickboot_app.bin`: `c7fbcc918a83979e2cb7185c5f27f8c990923f059feb8d4fe4d664e10ec0967f`
  - `quickboot_merged.bin`: `a0b55db2790f8e21b26f7173a1f6187fd5ea061c734b1b82e1deac53a3c499d4`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/02-quickboot/test/test_quickboot.cpp`) — subsequence fuzzy scoring, tie-breakers, favorite prioritization, and FNV-1a favorite hash toggling.
- **Target Build**: `pio run -e cardputer-adv` succeeded with `ClickDeckCore 1.0.0`, `M5Cardputer 1.1.1`, and `M5Unified 0.3.1`.
- **Manual Hardware Checklist**: Verify `/apps/*.bin` SD scan, instant TCA8418 fuzzy filtering, `Tab` favorite star persistence, and `3s` / `1`-key last-app boot on physical K132-Adv.
