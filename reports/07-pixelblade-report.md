# Project 07 Completion Report: PixelBlade

- **Project**: `07-pixelblade`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`pixelblade_app.bin`) | `580,352` bytes (`17.4%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `25,604` bytes (`7.8%`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `302,076` bytes (`295.0 KB`) | `>= 200 KB` | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `pixelblade_app.bin`: `91c8e38702adf67d61a4a3517ea0e167fefd7a049d9accc5c94a91ba25d4f30e`
  - `pixelblade_merged.bin`: `adc77ef91d0297139f00ce3fd5598c5c2af136d08ca3b5de944bbdccc97e4280`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/07-pixelblade/test/test_pixelblade.cpp`) — seeded room generation, walkability, parry cooldown, and top-5 high score insertion.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly.
