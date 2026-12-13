# PartyBox AP — Firmware Specification (`17-partybox-ap`)

- **Role**: Offline multiplayer SoftAP (`ClickDeck-Party`) + `DNSServer` captive portal serving **12 mobile browser party games** (`Trivia`, `Reaction Duel`, `Drawing`, `Word Scramble`, `Connect 4`, `Chess`, `Pong`, `Tic-Tac-Toe`, `Memory Match`, `RPS`, `Hot Potato`, `Color Tap`)
- **Features**: On-screen QR join code, 8-player JSON lobby/score sync, custom SD `/partybox/trivia/*.json` loader (`ScopedSpiLock`), ES8311 host SFX
- **Budget**: Static RAM `< 68 KB`; gzipped HTML5/JS in PROGMEM; Flash `< 1.6 MB`
