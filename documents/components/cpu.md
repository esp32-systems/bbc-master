# The processors

- **`cpu65c02`**, for the Master : the Commander X16's. It passes Klaus Dormann's tests. It has instructions that the Master's 65C12 hasn't (RMB, SMB, BBR, BBS, WAI and STP). Those do nothing on the real one.
- **`cpu6502`**, for the B and B+ : the Atari's, which is the C128's, with every undocumented instruction. It passes all of SingleStepTests'. Its `m65_execute.h` has two changes here : `pc` and the cycles can be used by the memory's macros at a reset, and `M65_PLACE` says where its code goes.

`CPUExecute()` and the rest, in `bbc_memory.c`, use whichever the model has.

**On the board only the 65C12's code is in internal RAM**, as there isn't room for both. The 6502 runs from flash, through the cache. Both have their tables in internal RAM (`linker.lf`).

## The debugger : `components/cpu6502/debugger`

It is the one that the Oric's emulator has, but for either processor. `DBGSetCPU()` is given where that processor's registers and breakpoints are, and how to run and disassemble it. It is called at each reset.
