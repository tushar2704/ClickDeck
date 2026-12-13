# NanoPet ADV — Firmware Specification (`15-nanopet-adv`)

- **Features**:
  - Original clean-room pixel pocket pet (`Egg -> Hatchling -> Spark -> CyberCat`)
  - RTC + NVS elapsed-time persistence (`RTC_DATA_ATTR` + NVS `last_epoch`)
  - **BMI270 Step-Counter Rewards**: Peak-crossing pedometer (`|a| - 1g` threshold) awarding Energy & Coins
  - ES8311 retro alert beeps & microSD `/nanopet/save.json` backup/restore under `ScopedSpiLock`
- **Budget**: Static RAM `< 44 KB`; Flash `< 750 KB`
