// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The BBC Master emulator, on the board and on the PC.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      In the runtime, these options can be given (help.txt has them too) :
//
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save all 128K of RAM when it closes
//          -type <text>        Type this once it is ready. \n is RETURN
//

#include "bbc.h"
#include "bbc_machine.h"
#include <string.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define READY_FRAMES    (420)

static ROMFILE roms[BBC_ROMS + 1] = { { "mos320.ic24",0x20000 },{ "saa5050",960 },{ NULL } }; // In BBCROM's order

static void _Idle(void) { }

static bool _SavePicture(const char *name) {
    FILE *f = fopen(name,"wb");
    if (f == NULL) { LOG("Can't write %s",name);return false; }
    VIDRedraw();BBCRunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

int MAINPROGRAM(void) {
    uint32_t wanted = 0;
    const char *picture = NULL,*dump = NULL,*text = NULL;
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    if (!BBCInitialise()) { LOG("Not enough memory");return 1; }
    if (!ROMLoad("bbc",roms,_Idle)) return 1;
    BBCSetROMs(roms);
    BBCReset();
    for (int i = 0;i + 1 < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-speed") == 0) BBCSetSpeed(atoi(value));
        if (strcmp(option,"-frames") == 0) wanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) picture = value;
        if (strcmp(option,"-dump") == 0) dump = value;
        if (strcmp(option,"-type") == 0) text = value;
    }
    static char typed[512];
    if (text != NULL) {
        int n = 0;
        for (const char *p = text;*p != '\0' && n < (int)sizeof(typed) - 1;p++) {
            if (p[0] == '\\' && p[1] == 'n') { typed[n++] = '\n';p++; } else typed[n++] = *p;
        }
    }
    const BBCSTATISTICS *s = BBCGetStatistics();
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        while (BBCUpdate()) {
            if (text != NULL && s->frames == READY_FRAMES) KEYType(typed);
            if (wanted != 0 && s->frames >= wanted) goto done;
            if (BBCGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        COMUpdate();
    }
done:
    if (dump != NULL) { FILE *f = fopen(dump,"wb");if (f != NULL) { fwrite(bbcMemory.ram,1,BBC_RAM,f);fclose(f); } }
    return (picture == NULL || _SavePicture(picture)) ? 0 : 1;
}
