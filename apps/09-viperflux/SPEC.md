# ViperFlux — Firmware Specification (`09-viperflux`)

- **Genre**: Arcade Snake (`240x105` `M5Canvas`, `30x13` grid of `8x8` tiles)
- **Modes**: `1` Classic, `2` Portal (paired wormholes), `3` BMI270 Gravity-Tilt
- **Multiplayer**: Local 2-player ESP-NOW (`WiFi.mode(WIFI_STA)` + `esp_now_send` broadcast state sync; Wi-Fi deinitialized when in solo mode)
- **Budget**: Static RAM `< 55 KB`; Flash `< 850 KB`
