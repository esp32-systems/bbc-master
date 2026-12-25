// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vidproc.c
//      Purpose :   The BBC's video ULA, and the SAA5050 (teletext).
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each byte is made into pixels when the machine gives it, so the palette can change in the middle of a line.
//
//      A byte is shifted left as it is shown, with ones coming in. Its bits 7, 5, 3 and 1 are the colour. How far it is shifted
//      in a byte's time is the number of pixels in it. That is slow to work out, so what each byte looks like is kept until
//      the colours or the mode change.
//

#include <string.h>
#include "vidproc_module.h"

#define FLASH           (0x01)                                                      // The control register
#define TELETEXT        (0x02)
#define FAST            (0x10)
#define CURSOR_FIRST    (0x80)
#define CURSOR_SECOND   (0x40)
#define CURSOR_REST     (0x20)

static void _Colours(VIDPROC *v) {
    for (int i = 0;i < 16;i++) {
        const int p = v->palette[i];
        v->colours[i] = ((p & 8) && (v->control & FLASH)) ? p & 7 : (p & 7) ^ 7;
    }
    v->version++;
}

void ULASetFont(VIDPROC *v,const uint8_t *font) { v->font = font; }
void ULAReset(VIDPROC *v) { const uint8_t *font = v->font;memset(v,0,sizeof(*v));v->font = font;v->cursor = -1;_Colours(v); }
bool ULAIsFast(const VIDPROC *v) { return (v->control & FAST) != 0; }

void KEEPINRAM(ULAWrite)(VIDPROC *v,int reg,uint8_t d) {
    if (reg == 0) v->control = d; else v->palette[d >> 4] = d & 15;
    _Colours(v);
}

void KEEPINRAM(ULAStartLine)(VIDPROC *v,int line,bool isNewRow,bool isNewFrame,bool isShown) {
    if (isShown) memset(v->pixels,0,sizeof(v->pixels));
    v->isTeletext = (v->control & TELETEXT) != 0;v->cursor = -1;
    v->ink = 7;v->paper = 0;v->held = 0;
    v->isGraphics = v->isSeparated = v->isHolding = v->isFlashing = v->isDouble = v->isHidden = v->heldSeparated = false;
    if (isNewFrame) { v->frames++;v->isBottom = v->hadDouble = false; }
    else if (isNewRow) { v->isBottom = v->hadDouble && !v->isBottom;v->hadDouble = false; }
}

/**
 * @return     A row of a character : 6 pixels, bit 5 on the left
 */
static int _Shape(const VIDPROC *v,int c,int row,bool isGraphics,bool isSeparated) {
    if (isGraphics && (c & 0x20)) {                                                 // Six blocks : 3, 4 and 3 rows
        const int block = (row < 3) ? 0 : (row < 7) ? 1 : 2;
        const int left = (c >> (block * 2)) & 1,right = (block == 2) ? (c >> 6) & 1 : (c >> (block * 2 + 1)) & 1;
        if (isSeparated && (row == 2 || row == 6 || row == 9)) return 0;
        return isSeparated ? (left ? 0x18 : 0) | (right ? 0x03 : 0) : (left ? 0x38 : 0) | (right ? 0x07 : 0);
    }
    return (v->font == NULL || c < 32) ? 0 : v->font[(c - 32) * 10 + row];
}

/**
 * @brief      A character of teletext. Codes under 32 change the colours and so on. Some of them work at once, and some after.
 */
static void _Teletext(VIDPROC *v,uint8_t *to,uint8_t d,int line,bool isInverse) {
    int c = d & 0x7F,row = line >> 1;
    int shape;
    const int ink = v->ink;
    bool isGraphics = v->isGraphics,isSeparated = v->isSeparated,wasHidden = v->isHidden,wasFlashing = v->isFlashing;
    int nextInk = ink;
    if (c < 32) {
        bool nextGraphics = isGraphics,nextHolding = v->isHolding,nextFlashing = v->isFlashing,nextDouble = v->isDouble;
        bool clears = false;
        if ((c & 15) >= 1 && (c & 15) <= 7) { nextInk = c & 7;nextGraphics = c >= 16;v->isHidden = false;clears = nextGraphics != isGraphics; }
        switch (c) {
            case 8:     nextFlashing = true;break;
            case 9:     v->isFlashing = wasFlashing = nextFlashing = false;break;
            case 12:    clears = v->isDouble;v->isDouble = nextDouble = false;break;
            case 13:    clears = !v->isDouble;nextDouble = v->hadDouble = true;break;
            case 24:    v->isHidden = wasHidden = true;break;
            case 25:    v->isSeparated = isSeparated = false;break;
            case 26:    v->isSeparated = isSeparated = true;break;
            case 28:    v->paper = 0;break;
            case 29:    v->paper = ink;break;
            case 30:    v->isHolding = nextHolding = true;break;
            case 31:    nextHolding = false;break;
        }
        if (v->isDouble) row = (v->isBottom ? 5 : 0) + row / 2; else if (v->isBottom) row = -1;
        shape = (v->isHolding && isGraphics && v->held != 0 && row >= 0) ? _Shape(v,v->held,row,true,v->heldSeparated) : 0;
        if (clears) v->held = 0;
        v->isGraphics = nextGraphics;v->isHolding = nextHolding;v->isFlashing = nextFlashing;v->isDouble = nextDouble;
    } else {
        if (v->isDouble) row = (v->isBottom ? 5 : 0) + row / 2; else if (v->isBottom) row = -1; // Under a double one, others are blank.
        shape = (row < 0) ? 0 : _Shape(v,c,row,isGraphics,isSeparated);
        if (isGraphics && (c & 0x20)) { v->held = c;v->heldSeparated = isSeparated; }
    }
    if (wasHidden || (wasFlashing && (v->frames & 63) < 16)) shape = 0;
    const uint8_t swap = isInverse ? 7 : 0;
    for (int i = 0;i < 6;i++,to += 2) to[0] = to[1] = ((shape & (0x20 >> i)) ? ink : v->paper) ^ swap;
    v->ink = nextInk;
}

/**
 * @brief      Work out what a byte looks like : 8 pixels of mode 0's, or 16.
 */
static void KEEPINRAM(_MakeShape)(VIDPROC *v,uint8_t d) {
    const int width = ULA_BYTE * ((v->control & FAST) ? 1 : 2),size = 8 >> ((v->control >> 2) & 3);
    uint8_t *to = (uint8_t *)v->shapes[d];
    uint32_t bits = d;
    for (int i = 0;i < width;i += size) {
        const uint8_t c = v->colours[((bits >> 4) & 8) | ((bits >> 3) & 4) | ((bits >> 2) & 2) | ((bits >> 1) & 1)];
        for (int j = 0;j < size;j++) *to++ = c;
        bits = (bits << 1) | 1;
    }
    v->madeFor[d] = v->version;
}

void KEEPINRAM(ULAByte)(VIDPROC *v,int x,uint8_t d,int line,bool isBlank,bool isCursor) {
    if (isCursor) v->cursor = 0;
    bool isInverse = false;
    if (v->cursor >= 0) {
        isInverse = v->control & ((v->cursor == 0) ? CURSOR_FIRST : (v->cursor == 1) ? CURSOR_SECOND : CURSOR_REST);
        if (++v->cursor > 3) v->cursor = -1;
    }
    if (v->isTeletext) {
        x = x * 3 / 4;
        if (x >= 0 && x + 12 <= ULA_TTX_PIXELS) _Teletext(v,v->pixels + x,d,line,isInverse);
        return;
    }
    const bool isFast = (v->control & FAST) != 0;
    if (x < 0 || x + (isFast ? ULA_BYTE : ULA_BYTE * 2) > ULA_PIXELS) return;
    uint64_t *to = (uint64_t *)(v->pixels + x);                                     // (x is always a multiple of 8.)
    const uint64_t swap = isInverse ? 0x0707070707070707 : 0;
    if (isBlank) { to[0] = swap;if (!isFast) to[1] = swap;return; }
    if (v->madeFor[d] != v->version) _MakeShape(v,d);
    to[0] = v->shapes[d][0] ^ swap;
    if (!isFast) to[1] = v->shapes[d][1] ^ swap;
}
