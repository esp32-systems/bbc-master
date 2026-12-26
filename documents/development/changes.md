# Changes, newest first

## 26th December 2026 : version 1.2

- **43 games** were each played for 20 minutes, at random. None crashed.
- **The board's green LED flashes while something loads.**
- **The VIA's timer 1 doesn't go off again after a one shot** if free running is turned on later, until the timer is written. The Oric's ROM showed it.
- **Tapes load about three times quicker** than they did : each byte comes soon after the last is taken. 89 tapes load the same as at the real speed.
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.

## 26th December 2026

- **Version 1.1.**
- Tapes : `.uef`, loading and saving.
- Empty disks and tapes can be made from the menu.
- The debugger, on Scroll Lock, for both processors.
- Turbo : the CPU alone made faster.
- The Model B and B+ have RAM in sockets 4 to 7.
- **It is quicker on the board.** Only the lines that have changed are queued. At BASIC's prompt the Master takes 63% of core 0, not 79%.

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
