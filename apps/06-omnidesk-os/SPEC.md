# OmniDesk OS — Firmware Specification (`06-omnidesk-os`)

## 1. Overview
**OmniDesk OS** pairs a native `240x135` Cardputer-Adv launcher (`Desk`, `Notes`, `Q&A`, `Net/PIN`) with a PIN-authenticated browser workstation served from microSD `/www/` (with compact PROGMEM fallback), supporting file transfer, Markdown note sync, device telemetry, and an offline SD keyword-vector (TF-IDF/BM25) Q&A retriever.

## 2. FreeRTOS & Zero-PSRAM Budget
- Static RAM `< 70 KB`; streaming file & Q&A chunk buffers `<= 4 KB` (never loading full corpus into RAM).
- Constant-time 6-digit PIN authentication + 8-slot session token table.
- All SD `/www/`, `/notes/`, and `/kb/` reads/writes serialized under `ScopedSpiLock(kPinSdCs)`.
