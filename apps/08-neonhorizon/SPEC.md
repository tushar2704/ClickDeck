# NeonHorizon — Firmware Specification (`08-neonhorizon`)

- **Genre**: 30+ FPS pseudo-3D horizon racer (`240x105` 8-bit `M5Canvas`)
- **Controls**: BMI270 roll-tilt steering (`[M]` toggle) + TCA8418 keyboard (`A`/`D`, `W`/`Space` throttle, `S` brake)
- **Features**: Dynamic road curvature, rival traffic, ES8311 RPM synth tones, SD ghost-lap persistence (`/neonhorizon/ghost.bin` under `ScopedSpiLock`)
- **Budget**: Static RAM `< 50 KB`; Flash `< 750 KB`
