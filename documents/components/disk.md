# Disks

**`wd1793`** is the Oric's, as a WD1770. It has one addition : single density, where a byte takes 64us instead of 32, which DFS uses. A disk in the other density has nothing on it, so DFS can tell them apart.

**`bbc/src/bbc_disk.c`** makes whole tracks from a file's sectors, as the controller looks for their marks. When a track has been written to, its sectors are taken out of it and put back in the file, a second after the last of it.

| | |
| --- | --- |
| `.ssd` `.dsd` | 10 sectors of 256 bytes, from 0. In a `.dsd`, each track's two sides are together |
| `.adf` `.adl` | 16 of them |

A `.ssd` may stop early. It gets longer when more of it is written.

The drive's register is at `FE24` on the Master. The B and B+ have it at `FE80`, with its bits in other places : `_DiskControl()`. There it can't be read, and their DFS looks to see that it can't.
