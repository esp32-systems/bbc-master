# The ROMs

They aren't free to publish, so they aren't here. On this PC they are in `build/roms/bbc`.

| Machine | File | Size | CRC | |
| --- | --- | --- | --- | --- |
| Master 128 | `mos320.ic24` | 128K | `0f747ebe` | MAME's `bbcm`. The whole of it, MOS 3.20 |
| | `mos320-parts.rom` | 128K | `0133a7b7` | The same, made from separate ROMs, without View and ViewSheet |
| Model B | `os12.rom` | 16K | `3c14fc70` | The MOS, 1.20 |
| | `basic2.rom` | 16K | `79434781` | BASIC 2 |
| | `dfs090.rom` | 8K | `3ce609cf` | Disks, with an 8271 |
| B+ | `bpos2.ic71` | 32K | `9f356396` | The MOS and BASIC |
| | `ddfs223.rom` | 16K | `7891f9b7` | Disks, with a WD1770 |
| All | `saa5050` | 960 | `6298fc0b` | Mode 7's characters : 96 of 10 rows, bit 4 on the left. MAME's is another version, `201490f3` |

## The Master's, in parts

Eight of 16K, in this order : MOS 3.20, then banks 9 to 15, which are DFS 2.24, ViewSheet, Edit, BASIC 4, ADFS 1.50, View and Terminal. In `mos320-parts.rom`, ViewSheet and View are empty. MAME starts it as far as the MOS's `*`, with blank settings. It has not been compared with the real ROM, as there isn't one here.
