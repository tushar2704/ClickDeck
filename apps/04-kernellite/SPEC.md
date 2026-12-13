# KernelLite — Firmware Specification (`04-kernellite`)

## 1. Overview
**KernelLite** is a clean-room modular micro-OS exposing a command interpreter over both the `240x135` ST7789V2 LCD console and USB-CDC serial (`115200` baud), supporting FAT32 VFS navigation, environment variables, batch scripting, and hardware diagnostics.

## 2. 240x135 Wireframe
```text
+--------------------------------------------------+ 0 px
| KernelLite     [SD] [85%][||||]                  | 16 px Status Bar
+--------------------------------------------------+
| kl:/> ls /apps                                   |
|   slateos.bin      1048K                         |
|   pixelblade.bin    684K                         |
| kl:/> diag                                       |
|   Heap: 268KB | MaxBlk: 180KB | BMI270 OK        |
| kl:/> _                                          | 105 px Terminal
+--------------------------------------------------+ 121 px
| [Up/Dn]Hist [Tab]Comp [PgUp/Dn]Scroll [Fn+C]Dim  | 14 px Key-Hint Strip
+--------------------------------------------------+ 135 px
```

## 3. FreeRTOS & Zero-PSRAM Budget
- Static RAM `< 55 KB`; 48-line x 40-col LCD scrollback (`~2 KB`); 16-entry x 96-char history (`1.5 KB`).
- All FAT32 VFS commands serialized through `ScopedSpiLock(kPinSdCs)`.
