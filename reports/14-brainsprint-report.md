# Project 14 Completion Report: BrainSprint

- **Project**: `14-brainsprint`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`brainsprint_app.bin`) | `572,576` bytes (`17.1%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `24,404` bytes (`7.4%`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `303,276` bytes (`296.2 KB`) | `>= 200 KB` | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `brainsprint_app.bin`: `293e2cb3cd63f9d7f1957998d2ae47449f8e1fc40384384117e1a3dd5cdbb381`
  - `brainsprint_merged.bin`: `9a300faabce045ba155e6ed42a10073a09a166f4775db36f5837a5ee56c55e7e`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/14-brainsprint/test/test_brainsprint.cpp`) — adaptive tier scaling, hex/dec evaluation, and streak reset.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly.
