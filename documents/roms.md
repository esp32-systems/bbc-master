# The ROMs

They aren't free to publish, so they aren't here. On this PC they are in `build/roms/bbc`.

| Machine | File | Size | CRC | |
| --- | --- | --- | --- | --- |
| Master 128 | `mos320.ic24` | 128K | `0f747ebe` | MAME's `bbcm`. The whole of it, MOS 3.20 |
| Model B | `os12.rom` | 16K | `3c14fc70` | The MOS, 1.20 |
| | `basic2.rom` | 16K | `79434781` | BASIC 2 |
| | `ddfs223.rom` | 16K | `7891f9b7` | Disks, with a WD1770. It can do without |
| B+ | `bpos2.ic71` | 32K | `9f356396` | The MOS and BASIC |
| | `ddfs223.rom` | 16K | `7891f9b7` | Disks, with a WD1770. It can do without |
| All | `saa5050` | 960 | `6298fc0b` | Mode 7's characters : 96 of 10 rows, bit 4 on the left. MAME's is another version, `201490f3` |

## The Master's, in parts

Eight of 16K, in this order : MOS 3.20, then banks 9 to 15, which are DFS 2.24, ViewSheet, Edit, BASIC 4, ADFS 1.50, View and Terminal.

Only those of the model that is chosen have to be there, and `saa5050`.
