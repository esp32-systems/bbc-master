# What it doesn't do

## What it hasn't got

- Second processors, printers, the serial port, the user port, Econet and speech.
- The Model B's first disk controller, an 8271. It has the later one, a WD1770, so disks whose protection needs an 8271 don't work.
- ADFS on the Model B and B+.
- The Master Compact.

## What differs

- A tape takes some of a minute on the board (Commando : 42 seconds, and minutes on a real one) : each byte comes soon after the last is taken, tones are cut short, and it all runs flat out, which is about 2.5 times real speed there. A program that does a lot while it loads could miss a byte : "Tapes load", "Normal" is as a real one.
- Tapes are bytes, tones and silence. Security waves, phases, and other things that only a real tape recorder would notice are passed over.
- Teletext's characters are drawn 12 by 20, as the real chip rounds them, then made to fit the display.
- Interlace isn't shown.
- `*TIME` on the Master gives the year as 1926. That is its MOS, which always puts 19 in front.
- A 6845 that is programmed to make several short pictures in each frame is followed, but it has been tried with few programs.
