# Project 08 Completion Report: NeonHorizon

- **Project**: `08-neonhorizon`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`neonhorizon_app.bin`) | `607,728` bytes (`18.2%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `29,556` bytes (`9.0%`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `298,124` bytes (`291.1 KB`) | `>= 200 KB` | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `neonhorizon_app.bin`: `2701cd5dcef10e6712e05b12210f4f5daa66d72169e97a204497ae30e6046fae`
  - `neonhorizon_merged.bin`: `eef17f3df3a89f495c4c7ce7547a51359b8bfd816e9ee367b5bd8829096b008d`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/08-neonhorizon/test/test_neonhorizon.cpp`) — acceleration, curvature drift, and lap progression physics.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly.
