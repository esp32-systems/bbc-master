# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**It is only a framework.** It has no BBC in it yet. `source/tests/testdisplay` is all that runs : on the PC without stopping, though its picture has not been looked at, and it builds for the board. The 65C02, VIA and sound chip are copied from other projects and build, but nothing uses them.

- `source/components/control` and `source/scripts/control.py` are still the Atari's, and aren't built. They are to be changed when there is a machine.
- `source/components/cpu65c02/debugger` is still the X16's, and isn't built either.
- It has only a local repository.
- The ROMs are in `build/roms/bbc`, all but the teletext characters : `../roms.md`. The programs are in the owner's `~/Downloads/Acorn_BBC_TOSEC_2012_04_23.zip`.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores.
