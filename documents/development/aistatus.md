# Where it has got to

**Version 1.2 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (26th December 2026).

For whoever picks this up. Read it first, then `plans.md`.

**On the PC, a Master 128, a Model B and a B+ start, and games run from their disks.** It runs on the board, at full speed, with eleven games. **Version 1.0 is released**, and its own files were tried on Linux, Windows (Wine) and the board. `../todo.md` has what is left.

- `../validation.md` has what was tried. Most games were started, not played, and nobody has listened to the sound.
- Many games are only for the Model B. If one doesn't start on the Master, try that before looking for a fault.
- `-load` holds SHIFT for the first 80 frames, so that the disk starts itself. `-type` starts after 150. Not every disk starts itself : some aren't marked to, or have no `!BOOT`.
- MAME's Master needs its settings memory to be set up before it is any use to compare with.
- The ROMs are in `build/roms/bbc` : `../roms.md`. The programs are in the owner's `~/Downloads/Acorn_BBC_TOSEC_2012_04_23.zip`.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores.
