# PixelBlade — Firmware Specification (`07-pixelblade`)

- **Genre**: 60 FPS top-down pixel dungeon crawler (`240x105` 8-bit `M5Canvas` = `25.2 KB`, zero flicker)
- **Mechanics**: Seeded procedural rooms, smooth camera scroll, slash (`Space`/`J`), **BMI270 shake-to-parry** (`[K]` fallback), ES8311 SFX, NVS top-5 high scores.
- **Budget**: Static RAM `< 60 KB` (canvas `25.2 KB` + `32x24` map `768 B`); Flash `< 800 KB`.
