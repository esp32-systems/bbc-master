// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      crtc.c
//      Purpose :   The 6845 : where each line of the picture is in memory.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It works by the line. The machine asks for each, then fetches the characters itself.
//

#include <string.h>
#include "crtc_module.h"

enum { TOTAL,SHOWN,SYNC_AT,SYNC_WIDTH,ROWS,ADJUST,ROWS_SHOWN,VSYNC_AT,MODE,LINES,CURSOR_START,CURSOR_END,START_HIGH,START_LOW,CURSOR_HIGH,CURSOR_LOW,PEN_HIGH,PEN_LOW };

static const uint8_t masks[CRTC_REGISTERS] = { 255,255,255,255,127,31,127,127,255,31,127,31,63,255,63,255,63,255 };

#define IS_SYNC_AND_VIDEO(c)    (((c)->r[MODE] & 3) == 3)

void CRTCReset(CRTC *c) { memset(c,0,sizeof(*c));c->r[TOTAL] = 127; }

void CRTCWrite(CRTC *c,int reg,uint8_t d) {
    if (reg == 0) c->selected = d & 31;
    else if (c->selected < PEN_HIGH) c->r[c->selected] = d & masks[c->selected];
}

uint8_t CRTCRead(const CRTC *c,int reg) {
    return (reg == 1 && c->selected >= START_HIGH && c->selected < CRTC_REGISTERS) ? c->r[c->selected] : 0;
}

static void _NewFrame(CRTC *c) {
    c->row = c->scan = c->adjust = 0;c->isAdjusting = false;
    c->rowStart = (c->r[START_HIGH] << 8) | c->r[START_LOW];
    c->fields++;c->isOdd = !c->isOdd;
}

void KEEPINRAM(CRTCNextLine)(CRTC *c) {
    const bool both = IS_SYNC_AND_VIDEO(c);
    const int last = both ? c->r[LINES] / 2 : c->r[LINES];
    if (c->isAdjusting) {
        if (++c->adjust >= c->r[ADJUST]) _NewFrame(c);
    } else if (c->scan == last) {
        c->scan = 0;
        c->rowStart = (c->rowStart + c->r[SHOWN]) & 0x3FFF;
        if (c->row == c->r[ROWS]) {
            if (c->r[ADJUST] != 0) { c->isAdjusting = true;c->adjust = 0;c->row = (c->row + 1) & 127; } else _NewFrame(c);
        } else c->row = (c->row + 1) & 127;
    } else c->scan = (c->scan + 1) & 31;
    if (c->sync > 0) c->sync--;
    c->isNewSync = c->row == c->r[VSYNC_AT] && c->scan == 0 && c->adjust == 0 && c->sync == 0;
    if (c->isNewSync) c->sync = (c->r[SYNC_WIDTH] >> 4) ? c->r[SYNC_WIDTH] >> 4 : 16;
    c->address = c->rowStart;
    c->line = both ? c->scan * 2 : c->scan;
    c->chars = c->r[TOTAL] + 1;
    c->shown = (c->row < c->r[ROWS_SHOWN] && !c->isAdjusting && (c->r[MODE] & 0x30) != 0x30) ? c->r[SHOWN] : 0;
    if (c->shown > c->chars) c->shown = c->chars;
}

bool KEEPINRAM(CRTCHasCursor)(const CRTC *c) {
    const int blink = (c->r[CURSOR_START] >> 5) & 3;
    if (blink == 1 || (blink == 2 && (c->fields & 8)) || (blink == 3 && (c->fields & 16))) return false;
    const int line = IS_SYNC_AND_VIDEO(c) ? c->line | 1 : c->line;
    return line >= (c->r[CURSOR_START] & 31) && c->line <= c->r[CURSOR_END];
}
