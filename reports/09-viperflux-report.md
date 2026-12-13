# Project 09 Completion Report: ViperFlux

- **Project**: `09-viperflux`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`viperflux_app.bin`) | `993,584` bytes (`29.7%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `49,436` bytes (`15.1%`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `278,244` bytes (`271.7 KB`) | `>= 200 KB` | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `viperflux_app.bin`: `e62979eac1431dd7116c35f63cfaa46e2bf989a8e68d0259ce4e0077c25410f1`
  - `viperflux_merged.bin`: `0d9ff5c638646ca8774adec692e5b5b3948532810565a2f2aa7349ebcc2f9fe6`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/09-viperflux/test/test_viperflux.cpp`) — 180-deg turn rejection, portal teleportation, and ESP-NOW CRC8 packet integrity.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly.
