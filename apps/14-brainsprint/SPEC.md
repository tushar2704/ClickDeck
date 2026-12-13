# BrainSprint — Firmware Specification (`14-brainsprint`)

- **Modes**: `1` Timed Sprint (`60s`), `2` Zen Mode, `3` Programmer Hex/Bin/Bitwise, `S` Daily Analytics chart
- **Adaptive Difficulty**: Tier `1..10` dynamically scales from streak and reaction speed
- **Persistence**: NVS rolling 14-session accuracy & avg response ms (`clk_bs`)
- **Budget**: Static RAM `< 40 KB`; Flash `< 750 KB`
