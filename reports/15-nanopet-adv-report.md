# Project 15 Completion Report: NanoPet ADV

- **Project**: `15-nanopet-adv`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`nanopet-adv_app.bin`) | `604,384` bytes (`18.1%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `24,424` bytes (`7.5%`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `303,256` bytes (`296.1 KB`) | `>= 200 KB` | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `nanopet-adv_app.bin`: `71fc80e79f5b9d261aa1e1edc81459c512c90c4374f9f7f49f801fcd54f47032`
  - `nanopet-adv_merged.bin`: `b70938cff93b5b6f9c03cb1cdbd0fdf51ff4ce78e9d6fa59a7ec4d652073355d`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/15-nanopet-adv/test/test_nanopet.cpp`) — elapsed decay, evolution stages, feeding, and BMI270 step-detector hysteresis.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly.
