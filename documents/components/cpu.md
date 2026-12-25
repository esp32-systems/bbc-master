# The processors

- **`cpu65c02`**, for the Master : the Commander X16's. It passes Klaus Dormann's tests. It has instructions that the Master's 65C12 hasn't (RMB, SMB, BBR, BBS, WAI and STP). Those do nothing on the real one.
- **`cpu6502`**, for the B and B+ : the Atari's, which is the C128's, with every undocumented instruction. It passes all of SingleStepTests'. Its `m65_execute.h` has one change here : `pc` and the cycles can be used by the memory's macros at a reset.

`CPUExecute()` and the rest, in `bbc_memory.c`, use whichever the model has.
