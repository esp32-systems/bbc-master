# Where it has got to

For whoever picks this up. Read it first, then `plans.md`.

**On the PC, a Master starts, and BASIC runs what is typed.** Every screen mode has been looked at : 0 to 7, the shadow ones, scrolling, colours, and teletext's double height. `*HELP` lists all its ROMs. It hasn't been on the board, and only pictures were checked.

- Disks work, with DFS and ADFS, one or two sides, and writing. Arcadians, Aviator, Castle Quest, Chuckie Egg, Citadel, Codename : Droid and Frak! start from theirs. None has been played.
- Sound works : a note's pitch was measured, but nobody has listened. The menu and settings (`bbc.cfg`) work, and keep what `*CONFIGURE` changes.
- `control.py` works. There is no debugger, turbo or joystick yet, and `cpu65c02/debugger` is still the X16's.
- 41 well-known games were started, as a Master. 32 show their title, instructions or game. Six don't start themselves, as their disks aren't marked to or have no `!BOOT`. Three are to be looked at : Ghouls stops with "Bad DIM at line 2", Magic Mushrooms goes back to the prompt, and Planetoid's screen stays empty. They may only want a Model B. MAME's Master couldn't say, as its settings memory has to be set up first.
- It compiles for the board, but hasn't been run there.
- `-load` holds SHIFT for the first 80 frames, so that the disk starts itself. `-type` starts after 150. Not every disk starts itself : some aren't marked to, or have no `!BOOT`.
- The clock chip keeps settings but not the time.
- It has only a local repository.
- The ROMs are in `build/roms/bbc` : `../roms.md`. The programs are in the owner's `~/Downloads/Acorn_BBC_TOSEC_2012_04_23.zip`.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores.
