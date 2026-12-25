# The ROMs

They aren't included, as they are copyright and aren't free to publish.

**Put them in `/roms/bbc` on the SD card.** On a PC that is `roms/bbc`, in the directory that the program is in, or `build/roms/bbc` if you built it yourself.

Only those of the model that you choose have to be there, and `saa5050`. If a model's ROMs are missing, the menu passes over it and says which file it needs.

| File | Model | Size | |
| --- | --- | --- | --- |
| `mos320.ic24` | Master 128 | 128K | The whole of its ROM : MOS 3.20, DFS 2.24, ViewSheet, Edit, BASIC 4, ADFS 1.50, View and Terminal |
| `os12.rom` | Model B | 16K | The MOS, 1.20 |
| `basic2.rom` | Model B | 16K | BASIC 2 |
| `bpos2.ic71` | Model B+ | 32K | BASIC 2, then the MOS, 2.0 |
| `ddfs223.rom` | B and B+ | 16K | DFS 2.23, for a WD1770. They start without it, but have no disks |
| `saa5050` | All | 960 | Mode 7's characters : 96 of 10 rows, bit 4 on the left |

## Where to get them

There is no official place to download them. They can be read from the chips of a machine that you own, with an EPROM reader : the names are those that MAME uses. `mos320.ic24` is one chip in a Master.

`source/scripts/getroms.py` finds them in a zip file or a directory, whatever they are called :

```
python3 source/scripts/getroms.py <zip file or directory>
```

## Their SHA-256s

These are of the files that it was tested with. They weren't compared with any from an official source, as there is none.

| | |
| --- | --- |
| `mos320.ic24` | `66f86b1161e2c91328755466a286523cdf7c37e155f2a3418c59768cf0733560` |
| `os12.rom` | `2d9fea69017864f6962704481829f95fee08446c8c3a13826d5d4e44000ac9de` |
| `basic2.rom` | `45bd55dc0f6f0f8f1fe9e2481de7def206565eec8f600ba3068b849ca4132079` |
| `bpos2.ic71` | `421241c9c2d7a85be59ab388bb4d43c75df43b9c7d2b5a30ea5a3e97fc72d538` |
| `ddfs223.rom` | `964c9ab33650b9429dd3eb513150b3110c607e0344f90d00ffaa546f982f66db` |
| `saa5050` | `9c0cfd34b87ff053df40f5989569dc7083d3dbe55708173cf5107f0ea07ca4fd` |
