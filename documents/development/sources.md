# Sources

**No code was copied from any source in the first table** : they were read for facts, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| The MOS and DFS 2.23, parts disassembled | How they look for a second processor and a disk controller, and how a 6845 is set up |
| MAME 0.289 | Run, to see that the Master's ROMs are whole |
| Klaus Dormann's and SingleStepTests' tests | Tests of the processors. Downloaded by the tests |

The rest of `hardware.md` is generally known, and was borne out by programs working.

What the ROMs are is in `../roms.md`. They are not free to publish, and aren't in the repository. Nor are the programs that it was tried with.

## Code from the owner's other projects

| | From | |
| --- | --- | --- |
| `environment`, `runtime`, `scripts`, `cpu6502`, `control`, `roms`, `display`, `usb`, `hid`, `keyboard`, `sound`, `storage`, `network`, `common`, the menu and settings | `atari-8-bit`, v1.0 and v1.0.1, which had most of it from `commodore-128` | Names changed, and the commands and menu are the BBC's |
| `cpu65c02`, `via` | `commander-x16` | |
| `sn76489` | `creativision` | At 4MHz |
| `wd1793` | `oric` | Single density added |

`crtc`, `vidproc` and `bbc` are new.

## Code by others

| | |
| --- | --- |
| `cpu6502` (`m65_execute.h`, `m65_state.c`) | Partly from xemu, by LGB. **GPL v2 or later**, so the whole program is GPL |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | The font, from the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is GPL version 3** (`LICENSE`), as the C128's is, with the parts by others in `NOTICE`.
