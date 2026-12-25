# Changes, newest first

## 25th December 2026

- **Version 1.0.**
- **The monitor is always 60Hz.** "Display" isn't in the menu any more (the owner). The machine itself is still 50Hz.
- A ROM that is copied to the card later is found when its model is chosen, without restarting the board.
- **It is quicker on the board.** Citadel and Repton 2 ran at half speed at their titles, and now have 40% and 65% to spare. While an interrupt was on, the CPU was run one instruction at a time. What each byte looks like is now kept, instead of worked out each time. 93 games give the same pictures and memory as before, on both models.
- **The board's screen no longer stays blank when it starts.** A frame cut short, as the BBC sets up its screen, left lines that the drawing task was never woken for, and nothing was drawn after that.
- **It runs on the board**, at full speed. Castle Quest was the first game there.
- Settings are saved on a new SD card : `/bbc` is made if it isn't there. The Master's battery memory isn't saved before there is any.
- Tests for the 6845 and the disk controller, and the rest of the documents.
- A Model B and a B+, joysticks, and the Master's clock. Only the chosen model's ROMs have to be there.
- The menu, settings and `control.py`.
- Sound.
- Disks, for DFS and ADFS.
- The first version : a Master that runs BASIC, in every screen mode.
