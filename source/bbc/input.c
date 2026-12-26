// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   The keys that are the emulator's, and typing.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Print Screen    The menu
//      Ctrl-Escape     Restart
//

#include <stdlib.h>
#include <string.h>
#include "bbc.h"
#include "bbc_machine.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"

#define CTRL            (0x11)                                                      // Either
#define BOOT_FRAMES     (80)                                                        // SHIFT is held for these, to start a disk.
#define READY_FRAMES    (150)                                                       // It is at the prompt by now.

static volatile bool resetWanted = false;
static char *toType = NULL;
static int waitFrames = 0;

/**
 * @brief      A key has gone down or up. (This is in the keyboard's task.)
 */
static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {
    if (!isDown || MENKey(code)) return;
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

void INPTypeWhenReady(const char *text) {
    free(toType);
    toType = strdup(text);
    waitFrames = 0;
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    if (toType != NULL) *to = '\0';
}

static void _Restart(bool hasDFS) { free(toType);toType = NULL;BBCSetDFS(hasDFS);BBCReset(); }
void INPRestart(void) { _Restart(true); }
void INPStartDisk(void) { INPRestart();KEYHoldShift(BOOT_FRAMES); }


//
//      A B or B+ is started without its disk ROM, so that it has the memory that programs on tape expect.
//
void INPStartTape(void) {
    _Restart(false);TAPRewind();
    INPTypeWhenReady(TAPCommand());
}

void INPFrame(void) {
    SETKeepSettings();
    if (toType == NULL || ++waitFrames < READY_FRAMES) return;
    KEYType(toType);
    free(toType);toType = NULL;
}

void INPUpdate(void) {
    for (int i = 0;i < 2;i++) {
        const HIDGAMEPAD *p = HIDReadGamepad(i);
        const bool isIn = p != NULL && p->connected;
        BBCSetStick(i,isIn ? (p->dx > 0) - (p->dx < 0) : 0,isIn ? (p->dy > 0) - (p->dy < 0) : 0,isIn && (p->a || p->b || p->x || p->y));
    }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
