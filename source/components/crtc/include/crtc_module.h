// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      crtc_module.h
//      Purpose :   The 6845 : where each line of the picture is in memory.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "common_module.h"

#define CRTC_REGISTERS  (18)

typedef struct {
    uint8_t r[CRTC_REGISTERS],selected;
    int row,scan,adjust;                                                            // Where it is. adjust : how many of the lines that end the frame have gone
    int sync;                                                                       // Lines of vertical sync left
    bool isAdjusting,isOdd;
    uint32_t fields;
    uint16_t rowStart;
    uint16_t address;                                                               // Of this line's first character
    int line;                                                                       // In its character. It counts in twos in "interlace sync and video"
    int chars,shown;                                                                // How long the line is, and how much is picture
    bool isNewSync;                                                                 // Vertical sync starts with this line.
} CRTC;

void CRTCReset(CRTC *c);
void CRTCWrite(CRTC *c,int reg,uint8_t d);                                          // 0 selects, 1 is the data
uint8_t CRTCRead(const CRTC *c,int reg);
void CRTCNextLine(CRTC *c);                                                         // Go on to the next line, and work out what it is
bool CRTCHasCursor(const CRTC *c);                                                  // on this line
