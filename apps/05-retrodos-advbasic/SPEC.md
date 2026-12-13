# RetroDOS + AdvBASIC — Firmware Specification (`05-retrodos-advbasic`)

## 1. Overview
**RetroDOS + AdvBASIC** pairs a classic DOS command shell (`SD:\>`) with an original clean-room BASIC interpreter featuring Cardputer-Adv hardware keywords for `240x135` graphics primitives, ES8311 polyphonic/MML tones, BMI270 reads, Grove Port A I2C reads, and microSD `.BAS` persistence.

## 2. 240x135 Wireframe
```text
+--------------------------------------------------+ 0 px
| RetroDOS+BASIC       [SD] [85%][||||]            | 16 px Status Bar
+--------------------------------------------------+
| SD:\> 10 CLS 0                                   |
| SD:\> 20 CIRCLE 120,60,25,14                     |
| SD:\> 30 PLAY "C4E4G4C5"                         |
| SD:\> RUN                                        |
| > _                                              | 105 px DOS/Canvas
+--------------------------------------------------+ 121 px
| [Ent]Exec [RUN] [LIST] [Ctrl+C]Break [Fn+C]Dim   | 14 px Key-Hint Strip
+--------------------------------------------------+ 135 px
```

## 3. FreeRTOS & Zero-PSRAM Budget
- Static RAM `< 55 KB`; fixed 128-line program arena (`~10.5 KB`) + 26 scalar/array slots (`~4 KB`).
- SD `SAVE`/`LOAD` and `DIR`/`TYPE`/`DEL` serialized via `ScopedSpiLock(kPinSdCs)`.
