# Project 05 Completion Report: RetroDOS + AdvBASIC

- **Project**: `05-retrodos-advbasic`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`retrodos-advbasic_app.bin`) | `638,656` bytes (`19.1%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `43,080` bytes (`13.1%`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `284,600` bytes (`277.9 KB`) | `>= 200 KB` | PASS |
| `esptool.py image_info` | 5 segments, Checksum `e9 (valid)`, SHA-256 valid | Valid ESP32-S3 image | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `retrodos-advbasic_app.bin`: `3ba3fc09c9679264126c6b98fd839bee0d5776f52f575e4a6c41bb397cb29777`
  - `retrodos-advbasic_merged.bin`: `fb3615bd671d52acd93c7237aeb8436fd9b2119a45e4f62cb77c5e74faa4caa8`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/05-retrodos-advbasic/test/test_advbasic.cpp`) — MML `PLAY` note-to-Hz conversion, `FOR/NEXT` loop, `GOSUB/RETURN`, `CIRCLE`, `IMU(X,Y,Z)`, and `GROVE_READ`.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly.
- **Manual Hardware Checklist**: Test DOS `DIR`/`SAVE`/`LOAD`, `240x135` graphics keywords, ES8311 `PLAY`, BMI270 `IMU()`, and Grove Port A `GROVE_READ()` on physical K132-Adv.
