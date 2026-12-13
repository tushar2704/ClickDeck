# Project 17 Completion Report: PartyBox AP

- **Project**: `17-partybox-ap`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`partybox-ap_app.bin`) | `1,074,336` bytes (`32.1%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `52,916` bytes (`16.1%`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `274,764` bytes (`268.3 KB`) | `>= 200 KB` | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `partybox-ap_app.bin`: `af68643475061615a446df3486e5b7101a735f5b425a06e11b5a5451e4622a55`
  - `partybox-ap_merged.bin`: `612afe655c0611ca41674453ef81ee3acf7932bbdeb8b0c457eb88679daea`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/17-partybox-ap/test/test_partybox.cpp`) — 8-player lobby management, scoring, and Connect 4 win detection.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly with `2,760` bytes gzipped 12-game mobile WebUI.
