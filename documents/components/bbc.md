# The machine : `components/bbc`

| | |
| --- | --- |
| `bbc_memory.c` | RAM, ROMs and the memory map. The 65C12 is built into it |
| `bbc_6502.c` | The B's and B+'s 6502, with the same map |
| `bbc_machine.c` | The chips' addresses, the slow data bus, joysticks, the clock, the models, and running a frame |
| `bbc_run.c` | Frames at the right speed, and pausing |
| `bbc_video.c` | Putting the lines on the display. On the board this is on core 1 |
| `bbc_keyboard.c` | Keys, and typing by itself |
| `bbc_disk.c` | Disks : `disk.md` |
| `bbc_serial.c` | The 6850, the serial ULA and tapes : `tape.md` |
| `bbc_inflate.c` | Tapes that are compressed |

**Memory** is a pointer for each page, to read and to write. NULL is a chip. There are two sets, as the MOS's screen code (at `C000` to `DFFF`) can use the shadow screen while everything else uses main memory. The B+ has the same idea, with one bit instead of three.

**Time** is in cycles of 2MHz. The VIAs are given half of it. A slow chip is only used in step with the 1MHz clock, so it costs one or two cycles more : `bbcSlow`.

**Turbo** gives the CPU several of its cycles in each of the machine's. How many is worked out after each frame, so that it takes 95% of its time : up by one at a time, and down at once.

**A frame** is from one vertical sync to the next. Before the MOS has set up the 6845 those are very short, so a frame is never less than 200 lines.

**An address with nothing at it reads `FE`**, from the bus. The MOS looks for a second processor this way, and `FF` would mean that there is one.
