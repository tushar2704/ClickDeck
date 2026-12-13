# Project 04 Completion Report: KernelLite

- **Project**: `04-kernellite`
- **Target**: M5Stack Cardputer-Adv (`K132-Adv`, `ESP32-S3FN8`, `8 MB` Flash, Zero PSRAM)
- **Status**: Compiled, Memory-Audited, Dual-Binary Packaged, Host Unit-Tested

## Build & Memory Audit

| Metric | Measured Value | Budget / Limit | Result |
| :--- | :--- | :--- | :--- |
| App Binary (`kernellite_app.bin`) | `607,712` bytes (`18.2%` of `ota_0`) | `< 3,200,000` bytes | PASS |
| Merged Binary (`kernellite_merged.bin`) | `673,248` bytes (`0x0` Web Serial) | `<= 8 MB` Flash | PASS |
| Static RAM (`.dram0.data + .dram0.bss`) | `30,192` bytes (`14,824` + `15,368`) | `< 102,400` bytes (`100 KB`) | PASS |
| Estimated Free SRAM Headroom | `297,488` bytes (`290.5 KB`) | `>= 200 KB` | PASS |
| `esptool.py image_info` | 5 segments, Checksum `ac (valid)`, SHA-256 valid | Valid ESP32-S3 image | PASS |

- **SHA-256 (`dist/SHA256SUMS`)**:
  - `kernellite_app.bin`: `852910c7661e1ea79002c592ea7fb9efb0a8647368e818a7af81fd6f007a685a`
  - `kernellite_merged.bin`: `f94bcd85017cc2b567da4b7b26eef107843f5d16a3f7114aac2c45f2fe09e2ca`

## Verification Summary
- **Native Unit Tests**: Passed (`apps/04-kernellite/test/test_kernellite.cpp`) — `EnvTable` + `$VAR`/`${VAR}`/`$?` expansion, quoted argument tokenizer, and VFS path canonicalizer.
- **Target Build**: `pio run -e cardputer-adv` succeeded cleanly.
- **Manual Hardware Checklist**: Test dual USB-CDC + LCD shell, FAT32 VFS commands (`ls`, `cd`, `cat`, `mkdir`, `cp`, `mv`, `df`), batch `run` scripts, and `diag` hardware probe on physical K132-Adv.
