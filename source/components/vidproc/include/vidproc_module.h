// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vidproc_module.h
//      Purpose :   The BBC's video ULA, and the SAA5050 (teletext).
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "common_module.h"

#define ULA_PIXELS      (768)                                                       // A line, in mode 0's pixels : 640, and 64 each side
#define ULA_TTX_PIXELS  (576)                                                       // Teletext's are wider : 12 to a character
#define ULA_BYTE        (8)                                                         // Mode 0's pixels in a byte's time, at 2MHz

typedef struct {
    uint8_t control,palette[16];
    uint8_t colours[16];                                                            // What each comes out as now, with flashing
    uint8_t pixels[ULA_PIXELS] __attribute__((aligned(8)));                         // This line, each 0 to 7
    uint64_t shapes[256][2];                                                        // What each byte looks like, in these colours. Made when it is wanted,
    uint32_t madeFor[256],version;                                                  // if this isn't the version : it goes up when they change
    bool isTeletext;                                                                // This line is.
    const uint8_t *font;
    int cursor;                                                                     // Characters of the cursor that have been drawn. -1 : none
    uint8_t ink,paper,held;                                                         // Teletext, along a line
    bool isGraphics,isSeparated,isHolding,isFlashing,isDouble,isHidden,heldSeparated;
    bool hadDouble,isBottom;                                                        // This row has some, and it is the second half of one that did
    uint32_t frames;
} VIDPROC;

void ULASetFont(VIDPROC *v,const uint8_t *font);                                    // 96 characters of 10 rows, bit 4 on the left
void ULAReset(VIDPROC *v);
void ULAWrite(VIDPROC *v,int reg,uint8_t d);
bool ULAIsFast(const VIDPROC *v);                                                   // The 6845's characters are at 2MHz, not 1
void ULAStartLine(VIDPROC *v,int line,bool isNewRow,bool isNewFrame,bool isShown);
void ULAByte(VIDPROC *v,int x,uint8_t d,int line,bool isBlank,bool isCursor);       // x is in mode 0's pixels
