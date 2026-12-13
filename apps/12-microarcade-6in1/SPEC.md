# MicroArcade 6-in-1 — Firmware Specification (`12-microarcade-6in1`)

- **Games**:
  1. Falling Blocks (7-bag + line clear)
  2. Paddle Bounce
  3. Brick Breaker (with **BMI270 tilt paddle** option)
  4. Gravity Flyer
  5. 2048 Merge (`4x4` grid)
  6. Vector Asteroids
- **Shared Systems**: Common `240x105` 8-bit `M5Canvas` (`25.2 KB`), ES8311 SFX, NVS per-game high scores (`clk_ma6`).
- **Budget**: Static RAM `< 58 KB`; unioned game state `< 4 KB`; Flash `< 850 KB`.
