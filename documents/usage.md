# Using it

It is a BBC Master 128, a Model B or a Model B+. It needs ROMs : see `roms.md`.

## On a PC

```
make -C source/bbc emulator
build/bbc -load game.ssd
build/bbc -model b -load game.ssd
```

It needs a C compiler, CMake and SDL3. `build/bbc --help` lists the options.

| | |
| --- | --- |
| `-model <name>` | `master` (as it is without this), `b`, `b+` |
| `-load <file>` | A disk from the PC, in drive 0. SHIFT is held as it starts, so the disk starts itself |
| `-a` `-b` `<path>` | A disk on the storage, in drive 0 or 1 |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when it has started. `\n` is RETURN |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory, or the sound |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Keys

Letters, digits and most signs are as they are on the PC's keys. The others :

| | |
| --- | --- |
| F1 to F9, F10 | f1 to f9, f0 |
| Escape | ESCAPE |
| F12 | BREAK |
| End | COPY |
| Backspace, Delete | DELETE |
| Print Screen | The menu |
| Ctrl-Escape | Restart, as if it was turned off and on |

Gamepads are the joysticks. Any of the four buttons fires.

## Disks

If a disk doesn't start itself, type `*CAT` to see what is on it, then `CHAIN "name"` for a BASIC program, or `*RUN name` for the others. On the Master, `*ADFS` and `*DISC` change between the two kinds.

| | |
| --- | --- |
| `.ssd` `.dsd` | DFS disks, of one side or two |
| `.adf` `.adl` | ADFS disks, the same. Only the Master has the ROM for these |

What is written to a disk is saved a second after the last of it.

**Many games were written for the Model B, and don't work on a real Master either.** Try that if one doesn't start.

## The menu

It chooses the model, the disks, the speed and the volume. The model changes at the next restart. What you choose is kept in `bbc.cfg`, which on the board is in `/bbc` on the SD card. So is whatever `*CONFIGURE` changes on the Master, which a real one keeps with a battery.
