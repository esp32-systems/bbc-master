# Tapes : `bbc_serial.c`

A `.uef` file is chunks : bytes, tones and silence. The bytes go straight to the 6850, and the waves aren't made. The file can be compressed with gzip, and most are.

- **The tape moves when the motor is on**, which is the top bit of the serial ULA. PLAY is always pressed.
- **A tone** makes a short pulse on the 6850's DCD, once it has lasted a fifth of a second. The MOS finds each block with that.
- **Recording** is when the MOS has the 6850 sending, with the motor on. It goes at the end of the tape, as bytes and tones.
- **The 6850 keeps a byte until its next bit is due**, before it says that it can have another. The MOS sends its first byte twice if it says so at once, and then can't load what it saved.
- **The kinds of chunk** : `100`, `104`, `110` to `113`, `116` and `117`. The rest are passed over.
- **Tapes load fast** : while the motor is on and there is some tape left, the machine runs flat out. It is a setting. On the board that is about three times as fast.

`source/tests/bbc/run.py` saves a program, and loads it from several kinds of file.
