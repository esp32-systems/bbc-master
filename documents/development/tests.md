# The tests

All run on the PC. None needs the board. Only the last needs ROMs, so GitHub runs the rest, each time.

| | Against | How long | |
| --- | --- | --- | --- |
| `make -C source/components/cpu65c02/test` | Klaus Dormann's tests | Seconds | The 65C02. It downloads them the first time |
| `make -C source/components/cpu6502/test test` | Tests for each opcode | Under a minute | The 6502. It downloads them the first time |
| `make -C source/components/crtc/test test` | Worked out | Seconds | The 6845 : lines, rows, syncs, addresses and the cursor, in the MOS's modes |
| `make -C source/components/wd1793/test test` | Worked out | Seconds | The disk controller : seeking, reading and writing, in both densities, and what goes wrong |
| `python3 source/tests/bbc/run.py` | BASIC | Under a minute | Tapes, turbo, and the RAM in the spare sockets, on each model |

The second can fail on GitHub because the server that its tests are from is busy (503). Run it again.

Not scripts, but done by hand : starting many programs and looking at the pictures (`../validation.md`).

A run that ends by itself, and leaves a picture to look at :

```
build/bbc -headless -speed 0 -frames 420 -type 'PRINT 6*7\n' -screenshot out.ppm
```
