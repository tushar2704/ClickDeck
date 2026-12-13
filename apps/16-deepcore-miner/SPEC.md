# DeepCore Miner — Firmware Specification (`16-deepcore-miner`)

- **Genre**: 2D subterranean digging & upgrade adventure (`240x105` 8-bit `M5Canvas`)
- **Features**:
  - Procedural ore biomes (`Topsoil`, `Basalt`, `Crystal Cavern`, `Magma Core`) in a `20x64` mine grid (`1.28 KB`)
  - Dynamic torch-radius lighting (`lightRadius^2` visibility falloff)
  - Surface upgrade shop (`[U]`: Drill Power, Torch Radius, Pack Capacity, Seismic Charges)
  - **BMI270 Shake-to-Detonate** (`[B]` fallback) clearing `3x3` rock radius
  - 3 persistent microSD save slots (`/deepcore/slot1..3.bin` under `ScopedSpiLock`)
- **Budget**: Static RAM `< 56 KB`; Flash `< 800 KB`
