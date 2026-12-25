# The plan

A BBC Master 128, for the Olimex ESP32-P4-PC, Linux and Windows, by `/aux/systems/common/reference.md`. **Then the machines that are nearly the same : the Model B, the B+ 128K, and perhaps the Master Compact.**

## Decided

- The Master comes first. It is 2MHz, with 128K, so the others are mostly it with less.
- Every part that another project here has already tested is used from there.

| Part | From |
| --- | --- |
| The framework, menu, settings and `control.py` | `atari-8-bit`, v1.0 |
| `cpu65c02` | `commander-x16`. Without the bit instructions (RMB, SMB, BBR, BBS), WAI and STP, which the Master's 65C12 hasn't got |
| `cpu6502`, for the Model B | `atari-8-bit` |
| `via` (two of them) | `commander-x16`, to be compared with `oric`'s |
| `sn76489` | `creativision` |
| WD1770 | `atariste`'s WD1772, which differs in how fast it steps |
| The 6845, SAA5050 (teletext), video ULA, keyboard, and 8271 for the Model B | New |

## The phases

- [x] 1. This plan, `hardware.md` and `aistatus.md`, and a local repository
- [x] 2. The framework, copied and renamed. *Done when `testdisplay` runs on the PC, and builds for the board*
- [ ] 3. The 65C12 (the core passes its tests), then its speed in the real memory map on the board
- [ ] 4. Memory, paged ROMs, VIAs and interrupts. *Done when the MOS waits for a key*
- [ ] 5. The picture (modes 0 to 7) and keyboard. *Done when a typed program runs*
- [ ] 6. Disks (`.ssd`, `.dsd`, `.adl`), as DFS and ADFS
- [ ] 7. The menu and settings
- [ ] 8. Sound
- [ ] 9. Changes in the middle of a picture, which Elite and many others depend on
- [ ] 10. Joysticks, the clock and its settings
- [ ] 11. Turbo
- [ ] 12. The Model B and B+
- [ ] 13. Tapes (`.uef`)
- [ ] 14. Real programs, compared with MAME, and what that finds put right
- [ ] 15. The rest of the documents, and version 1.0

## Put off till later

| Question | What was done meanwhile |
| --- | --- |
| View, ViewSheet and the real `mos320.ic24` haven't been found | One made from separate ROMs is used : `../roms.md` |
| Mode 7's characters (`saa5050`) haven't been found | Mode 7 is drawn with characters of our own, if they don't turn up |
| The second processor (Tube) | Left out until the rest works |
