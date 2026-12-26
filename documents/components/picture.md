# The picture

- **`crtc`** is the 6845. It says where each line of characters is in memory, when the syncs are, and where the cursor is. It knows nothing of what is drawn.
- **`vidproc`** is the video ULA, with the teletext chip. It turns a byte into pixels, with the palette as it is then.

A line is drawn in pieces : up to now whenever the ULA, the 6845 or ACCCON is written to, and the rest at its end. So a change halfway down, or halfway along, is in the right place. Elite needs that.

**A line is only queued for the display if it has changed.** Core 0 makes a checksum of its pixels, and keeps that in memory on the chip. On the board, copying a line to the queue takes several times as long as that.

A line has 768 pixels of mode 0's size, which are made half as big again. The 288 lines that are shown are made two and a half times as high.
