// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_keyboard.c
//      Purpose :   The BBC's keyboard, from a USB one, and typing by itself.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The letters, digits and RETURN are where they are on a PC. Others give what is on the PC's key. And :
//
//          F1 to F9, F10 (f0)              ESC  ESCAPE         End  COPY           F12  BREAK
//

#include <string.h>
#include "common_module.h"
#include "bbc_machine.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define SHIFT_KEY       (0x00)
#define CONTROL_KEY     (0x01)
#define SHIFT           (0x80)                                                      // Of a code : with SHIFT
#define NONE            (0xFF)

static const struct { uint8_t key,code,shifted; } keyMap[] = {                      // shifted NONE : the same key, with SHIFT
    { KEY_Q,0x10,NONE },{ KEY_3,0x11,NONE },{ KEY_4,0x12,NONE },{ KEY_5,0x13,NONE },{ KEY_F4,0x14,NONE },{ KEY_8,0x15,NONE },{ KEY_F7,0x16,NONE },
    { KEY_W,0x21,NONE },{ KEY_E,0x22,NONE },{ KEY_T,0x23,NONE },{ KEY_7,0x24,NONE },{ KEY_I,0x25,NONE },{ KEY_9,0x26,NONE },{ KEY_0,0x27,NONE },
    { KEY_F10,0x20,NONE },{ KEY_1,0x30,NONE },{ KEY_2,0x31,NONE },{ KEY_D,0x32,NONE },{ KEY_R,0x33,NONE },{ KEY_6,0x34,NONE },{ KEY_U,0x35,NONE },
    { KEY_O,0x36,NONE },{ KEY_P,0x37,NONE },{ KEY_CAPSLOCK,0x40,NONE },{ KEY_A,0x41,NONE },{ KEY_X,0x42,NONE },{ KEY_F,0x43,NONE },
    { KEY_Y,0x44,NONE },{ KEY_J,0x45,NONE },{ KEY_K,0x46,NONE },{ KEY_ENTER,0x49,NONE },{ KEY_KPENTER,0x49,NONE },{ KEY_S,0x51,NONE },
    { KEY_C,0x52,NONE },{ KEY_G,0x53,NONE },{ KEY_H,0x54,NONE },{ KEY_N,0x55,NONE },{ KEY_L,0x56,NONE },{ KEY_BACKSPACE,0x59,NONE },
    { KEY_DELETE,0x59,NONE },{ KEY_TAB,0x60,NONE },{ KEY_Z,0x61,NONE },{ KEY_SPACE,0x62,NONE },{ KEY_V,0x63,NONE },{ KEY_B,0x64,NONE },
    { KEY_M,0x65,NONE },{ KEY_COMMA,0x66,NONE },{ KEY_DOT,0x67,NONE },{ KEY_SLASH,0x68,NONE },{ KEY_END,0x69,NONE },{ KEY_ESC,0x70,NONE },
    { KEY_F1,0x71,NONE },{ KEY_F2,0x72,NONE },{ KEY_F3,0x73,NONE },{ KEY_F5,0x74,NONE },{ KEY_F6,0x75,NONE },{ KEY_F8,0x76,NONE },{ KEY_F9,0x77,NONE },
    { KEY_LEFT,0x19,NONE },{ KEY_DOWN,0x29,NONE },{ KEY_UP,0x39,NONE },{ KEY_RIGHT,0x79,NONE },
    { KEY_MINUS,0x17,0x28 },{ KEY_EQUAL,0x17|SHIFT,0x57|SHIFT },{ KEY_LEFTBRACE,0x38,NONE },{ KEY_RIGHTBRACE,0x58,NONE },
    { KEY_SEMICOLON,0x57,0x48 },{ KEY_APOSTROPHE,0x24|SHIFT,0x31|SHIFT },{ KEY_BACKSLASH,0x78,NONE },{ KEY_HASHTILDE,0x11|SHIFT,0x18|SHIFT },
    { KEY_GRAVE,0x47,0x18 }
};
#define KEYS            ((int)(sizeof(keyMap) / sizeof(keyMap[0])))

static uint16_t rows[8];                                                            // A bit for each key that is down

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

static const char typeChars[] = "q3458-^wet7i90_12dr6uop[axfyjk@:\nscghnl;]\t" "z vbm,./\\\x1B" "!\"#$%&'()=~|{}*+<>?";
static const uint8_t typeCodes[] = {
    0x10,0x11,0x12,0x13,0x15,0x17,0x18,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0x30,0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x38,0x41,0x42,0x43,0x44,0x45,
    0x46,0x47,0x48,0x49,0x51,0x52,0x53,0x54,0x55,0x56,0x57,0x58,0x60,0x61,0x62,0x63,0x64,0x65,0x66,0x67,0x68,0x78,0x70,
    0x30|SHIFT,0x31|SHIFT,0x11|SHIFT,0x12|SHIFT,0x13|SHIFT,0x34|SHIFT,0x24|SHIFT,0x15|SHIFT,0x26|SHIFT,0x17|SHIFT,0x18|SHIFT,0x78|SHIFT,
    0x38|SHIFT,0x58|SHIFT,0x48|SHIFT,0x57|SHIFT,0x66|SHIFT,0x67|SHIFT,0x68|SHIFT
};
_Static_assert(sizeof(typeChars) == sizeof(typeCodes) + 1,"Each character has a key");

#define DOWN_FRAMES     (3)
#define KEY_FRAMES      (6)
#define LINE_FRAMES     (15)

static char typing[512];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing

void KEYType(const char *text) { strncpy(typing,text,sizeof(typing) - 1);typeAt = typeFrame = 0; }
bool KEYIsTyping(void) { return typeAt >= 0; }

static int _Typed(void) {
    if (typeAt < 0) return -1;
    const uint8_t c = typing[typeAt];
    if (c == '\0') { typeAt = -1;return -1; }
    int code = -1;
    if (typeFrame < DOWN_FRAMES) {
        const char *p = strchr(typeChars,(c >= 'A' && c <= 'Z') ? c + 32 : c);
        if (p != NULL) code = typeCodes[p - typeChars];
    }
    if (++typeFrame >= ((c == '\n') ? LINE_FRAMES : KEY_FRAMES)) { typeFrame = 0;typeAt++; }
    return code;
}

// *******************************************************************************************
//
//                                      What is down
//
// *******************************************************************************************

bool KEYIsDown(int key) { return (rows[(key >> 4) & 7] >> (key & 15)) & 1; }

bool KEYAnyDown(int column) {
    uint16_t all = 0;
    for (int r = 1;r < 8;r++) all |= rows[r];
    return (column < 0) ? all != 0 : (all >> column) & 1;
}

static int shiftFrames = 0;
void KEYHoldShift(int frames) { shiftFrames = frames; }

static void _Press(int code) { rows[(code >> 4) & 7] |= 1 << (code & 15); }

void KEYUpdate(void) {
    static bool wasBreak = false;
    bool isShift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    const bool shift = isShift;
    memset(rows,0,sizeof(rows));
    for (int i = 0;i < KEYS;i++) {
        if (!KBDIsUSBKeyDown(keyMap[i].key)) continue;
        const bool other = shift && keyMap[i].shifted != NONE;
        const uint8_t code = other ? keyMap[i].shifted : keyMap[i].code;
        if (other || (code & SHIFT)) isShift = (code & SHIFT) != 0;
        _Press(code & 0x7F);
    }
    if (KBDIsUSBKeyDown(KEY_LEFTCTRL) || KBDIsUSBKeyDown(KEY_RIGHTCTRL)) _Press(CONTROL_KEY);
    const int typed = _Typed();
    if (typed >= 0) { _Press(typed & 0x7F);isShift = (typed & SHIFT) != 0; }
    if (shiftFrames > 0) { shiftFrames--;isShift = true; }
    if (isShift) _Press(SHIFT_KEY);
    const bool isBreak = KBDIsUSBKeyDown(KEY_F12);
    if (isBreak && !wasBreak) BBCPressBreak();
    wasBreak = isBreak;
}
