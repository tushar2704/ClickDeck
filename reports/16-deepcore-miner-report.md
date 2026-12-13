# Project 16 Completion Report: DeepCore Miner

- **Project**: `16-deepcore-miner`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`deepcore-miner_app.bin`) | `607,120` bytes (`18.2%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `26,028` bytes (`7.9%`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `301,652` bytes (`294.6 KB`) | `>= 200 KB` | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `deepcore-miner_app.bin`: `a74ec23a71176d27bc99b6413e19cc7a3ac77d436744730f9ac5cac39aa895e7`
  - `deepcore-miner_merged.bin`: `98a7c53ee8d27d041ff92b4a53d4a0aca163b3d7b1b020ff859fa6cb5dc0f0af`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/16-deepcore-miner/test/test_deepcore.cpp`) — ore world generation, digging, seismic charge blast, and torch-radius lighting.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly.
