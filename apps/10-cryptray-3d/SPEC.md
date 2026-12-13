# CryptRay 3D — Firmware Specification (`10-cryptray-3d`)

- **Genre**: Fixed-point `Q16.16` 3D raycasting FPS (`30+ FPS` without PSRAM, `240x105` 8-bit `M5Canvas`)
- **Features**: Textured walls, billboarded targets + Z-buffer, optional BMI270 gyro yaw (`[G]`), mini-map overlay (`[M]`), SD `.cmap` level packs under `ScopedSpiLock`, ES8311 synth SFX
- **Budget**: Static RAM `< 56 KB`; Flash `< 750 KB`
