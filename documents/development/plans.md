# The plan

A BBC Master 128, for the Olimex ESP32-P4-PC, Linux and Windows, by `/aux/systems/common/reference.md`. The Model B and B+ are in it too.

## Decided

- It is public on GitHub, at `esp32-systems/acorn-bbc-micro` (the owner, 25th December 2026).
- **Only the ROMs of the model that is chosen have to be there** (the owner, 25th December 2026). The others can be missing. Choosing a model without its ROMs says which files it needs, and stays as it was.
- The Master comes first. It is 2MHz, with 128K, so the others are mostly it with less.
- Every part that another project here has already tested is used from there.

| Part | From |
| --- | --- |
| The framework, menu, settings and `control.py` | `atari-8-bit`, v1.0 |
| `cpu65c02` | `commander-x16`. Without the bit instructions (RMB, SMB, BBR, BBS), WAI and STP, which the Master's 65C12 hasn't got |
| `cpu6502`, for the Model B | `atari-8-bit` |
| `via` (two of them) | `commander-x16`, to be compared with `oric`'s |
| `sn76489` | `creativision` |
| WD1770 | `oric`'s WD1793, which can be one |
| The 6845, SAA5050 (teletext), video ULA and keyboard | New |

## The phases

- [x] 1. This plan, `hardware.md` and `aistatus.md`, and a local repository
- [x] 2. The framework, copied and renamed. *Done when `testdisplay` runs on the PC, and builds for the board*
- [x] 3. The 65C12 (the core passes its tests), then its speed in the real memory map on the board
- [x] 4. Memory, paged ROMs, VIAs and interrupts. *Done when the MOS waits for a key*
- [x] 5. The picture (modes 0 to 7) and keyboard. *Done when a typed program runs*
- [x] 6. Disks (`.ssd`, `.dsd`, `.adl`), as DFS and ADFS
- [x] 7. The menu and settings
- [x] 8. Sound
- [x] 9. Changes in the middle of a picture, which Elite and many others depend on
- [x] 10. Joysticks, the clock and its settings
- [x] 12. The Model B and B+
- [x] 14. Real programs, compared with MAME, and what that finds put right
- [x] 15. The rest of the documents, and version 1.0
- [x] 16. Version 1.1 : tapes, turbo, the debugger, and RAM in the spare sockets

## Put off till later

| Question | What was done meanwhile |
| --- | --- |
| The second processor (Tube) | Left out |
| Tapes, turbo and the debugger | They weren't in version 1.0. Version 1.1 has them |
