# The real machine

This is from general knowledge. The MOS of each model, its DFS, and the programs in `../validation.md` all work with it as it is here.

## The Master 128

| | |
| --- | --- |
| CPU | 65C12 at 2MHz, and 1MHz while it uses a slow chip (most of $FC00 to $FEFF) |
| Memory | 128K : 32K main, 20K shadow screen, 12K private, and 64K as four "sideways" banks |
| ROM | 128K : the MOS, and seven paged ROMs (banks 9 to 15) |
| Picture | 50Hz, 312 lines of 64us. A 6845, the video ULA, and an SAA5050 for mode 7 |
| Sound | SN76489, at 4MHz |
| Disks | WD1770. DFS (`.ssd`, `.dsd`) and ADFS (`.adf`, `.adl`) |
| Clock | 146818, with 50 bytes that keep the settings |

## Memory

| | |
| --- | --- |
| `0000-2FFF` | Main |
| `3000-7FFF` | Main, or the shadow screen |
| `8000-BFFF` | The paged ROM or RAM in ROMSEL (`FE30`). Its bit 7 puts 4K of private memory at `8000-8FFF` |
| `C000-FBFF` | The MOS. ACCCON (`FE34`) can put 8K of private memory at `C000-DFFF` |
| `FC00-FEFF` | The chips |
| `FF00-FFFF` | The MOS |

ACCCON : bit 0 which screen is shown, 1 which one the MOS's screen code uses, 2 which one everything uses, 3 the private memory at `C000`, 7 raises an interrupt.

## The chips' addresses on the Master

| | | | |
| --- | --- | --- | --- |
| `FE00` | 6845 | `FE34` | ACCCON |
| `FE08` | Serial (6850) | `FE40` | System VIA : keyboard, sound, clock, screen's size |
| `FE10` | Serial ULA | `FE60` | User VIA : printer, user port |
| `FE18` | Analogue converter | `FE24` | Disk drive's control |
| `FE20` | Video ULA | `FE28` | WD1770 |
| `FE30` | ROMSEL | `FEE0` | Tube |

## The Model B and B+

| | B | B+ |
| --- | --- | --- |
| CPU | 6502 | The same |
| Memory | 32K | 64K : 32K main, 20K shadow screen, 12K private at `8000-AFFF` (ROMSEL's bit 7) |
| ROMSEL | `FE30` | The same |
| ACCCON | None | `FE34`. Bit 7 shows the shadow screen, and has the MOS's screen code use it |
| Disk controller | WD1770 at `FE84`, with its drive's register at `FE80`. Bits 0 and 1 choose the drive, 2 the side, 3 single density, and 5 is 0 to reset it. (The first ones had an 8271) | The same |
| Converter | `FEC0` | The same |

An address with nothing at it reads `FE`, which is what the bus had last. Reading `FE80` gives that too.
