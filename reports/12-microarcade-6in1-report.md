# Project 12 Completion Report: MicroArcade 6-in-1

- **Project**: `12-microarcade-6in1` *(deduplicated from #12/#13)*
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`microarcade-6in1_app.bin`) | `587,872` bytes (`17.6%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `25,364` bytes (`7.7%`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `302,316` bytes (`295.2 KB`) | `>= 200 KB` | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `microarcade-6in1_app.bin`: `4315391e8081142ea54b85b4266bf217b0d9302337d3ef2a3abcabd2f08c83b8`
  - `microarcade-6in1_merged.bin`: `fa20842971f77a63eacec65682b96aaf9673144a9e26980df247d2c58fe9d376`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/12-microarcade-6in1/test/test_microarcade.cpp`) — 2048 slide/merge, 7-bag generator, line clear, and AABB circle-rect collision.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly.
