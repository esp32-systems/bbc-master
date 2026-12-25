// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      crtctest.c
//      Purpose :   Tests the 6845 : lines, syncs, addresses and the cursor.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include "crtc_module.h"

static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

static void _Set(CRTC *c,const uint8_t *r) { CRTCReset(c);for (int i = 0;i < 16;i++) { CRTCWrite(c,0,i);CRTCWrite(c,1,r[i]); } }

/**
 * @brief      Go on to the first line of the next frame.
 */
static void _ToTop(CRTC *c) { do CRTCNextLine(c); while (!(c->row == 0 && c->scan == 0 && !c->isAdjusting)); }

static int _FrameLines(CRTC *c) { int n = 0;const uint32_t f = c->fields;while (c->fields == f) { CRTCNextLine(c);n++; } return n; }

int main(void) {
    static const uint8_t mode0[16] = { 127,80,98,0x28,38,0,32,34,0x01,7,0x67,8,0x06,0x00,0x06,0x00 }; //@ As the MOS has them
    static const uint8_t mode7[16] = { 63,40,51,0x24,30,2,25,27,0x93,18,0x72,19,0x28,0x00,0x28,0x00 };
    CRTC c;
    _Set(&c,mode0);_ToTop(&c);
    _Check("Mode 0 : a line is 128 characters, with 80 shown",c.chars == 128 && c.shown == 80);
    _Check("It starts at the address in registers 12 and 13",c.address == 0x600);
    CRTCNextLine(&c);
    _Check("The next line has the same address, and is line 1",c.address == 0x600 && c.line == 1);
    for (int i = 0;i < 7;i++) CRTCNextLine(&c);
    _Check("The next row is 80 characters on",c.address == 0x650 && c.line == 0 && c.row == 1);
    int shown = 0,syncAt = -1;
    _ToTop(&c);
    for (int i = 0;i < 312;i++) { if (c.shown > 0) shown++;if (c.isNewSync) syncAt = i;CRTCNextLine(&c); }
    _Check("256 lines are shown, and vertical sync is at line 272",shown == 256 && syncAt == 272);
    _FrameLines(&c);
    _Check("A frame is 312 lines",_FrameLines(&c) == 312);
    CRTCWrite(&c,0,5);CRTCWrite(&c,1,4);_FrameLines(&c);
    _Check("Register 5 adds lines",_FrameLines(&c) == 316);
    _Set(&c,mode7);_FrameLines(&c);
    _Check("Mode 7 : a frame is 312 lines",_FrameLines(&c) == 312);
    _ToTop(&c);CRTCNextLine(&c);
    _Check("Its lines count in twos, as it is interlaced",c.line == 2);
    for (int i = 0;i < 9;i++) CRTCNextLine(&c);
    _Check("Its rows are 10 lines",c.row == 1 && c.address == 0x2828);
    _Set(&c,mode0);CRTCWrite(&c,0,10);CRTCWrite(&c,1,0x07);_ToTop(&c);
    _Check("A cursor that starts at line 7 isn't on line 0",!CRTCHasCursor(&c));
    for (int i = 0;i < 7;i++) CRTCNextLine(&c);
    _Check("and is on line 7",CRTCHasCursor(&c));
    CRTCWrite(&c,0,10);CRTCWrite(&c,1,0x27);
    _Check("Its bit 5 hides it",!CRTCHasCursor(&c));
    CRTCWrite(&c,0,14);CRTCWrite(&c,1,0xFF);CRTCWrite(&c,0,15);CRTCWrite(&c,1,0x55);CRTCWrite(&c,0,14);
    _Check("The cursor's address can be read, 14 bits of it",CRTCRead(&c,1) == 0x3F);
    CRTCWrite(&c,0,1);
    _Check("The registers before 12 can't",CRTCRead(&c,1) == 0);
    printf("%d wrong\n",failed);
    return failed != 0;
}
