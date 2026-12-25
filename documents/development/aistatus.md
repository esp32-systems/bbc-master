# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**On the PC, a Master starts, and BASIC runs what is typed.** Every screen mode has been looked at : 0 to 7, the shadow ones, scrolling, colours, and teletext's double height. `*HELP` lists all its ROMs. It hasn't been on the board, and only pictures were checked.

- There are no disks, sound, menu, `control.py` or debugger yet. `source/components/control` is still the Atari's, `cpu65c02/debugger` is still the X16's, and neither is built.
- With no disk controller, the DFS waits some seconds before the prompt. So `-type` starts after 420 frames.
- The clock chip keeps settings but not the time.
- It has only a local repository.
- The ROMs are in `build/roms/bbc` : `../roms.md`. The programs are in the owner's `~/Downloads/Acorn_BBC_TOSEC_2012_04_23.zip`.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores.
