// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_machine.h
//      Purpose :   The BBC : its chips, clock, and running it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "bbc_memory.h"
#include "crtc_module.h"
#include "vidproc_module.h"
#include "via_module.h"
#include "roms_module.h"

#define BBC_CLOCK       (2000000)
#define BBC_LINES       (288)                                                       // Shown
#define BBC_FRAME       (312 * 128)                                                 // Cycles, usually
#define BBC_MAX_SPEED   (16)

typedef enum { ROM_MASTER,ROM_FONT,BBC_ROMS } BBCROM;                               // In the order that BBCSetROMs() has them

typedef struct {
    CRTC crtc;
    VIDPROC ula;
    VIA system,user;
    uint8_t latch;                                                                  // The system VIA's eight outputs (IC32)
    uint8_t clock[64],clockAt;                                                      // The 146818 : ten of time, four of control, then 50 of settings
} BBC;
extern BBC bbc;
extern int bbcSlow;                                                                 // What the last chip that was used cost

typedef struct { uint16_t line;bool isTeletext;uint8_t pixels[ULA_PIXELS]; } BBCLINE;
typedef struct { uint64_t cycles,busy;uint32_t frames,drawn; } BBCSTATISTICS;

bool BBCInitialise(void);
void BBCSetROMs(const ROMFILE *roms);
void BBCReset(void);                                                                // Turn it off, and on
void BBCPressBreak(void);
void BBCRunFrame(bool draw);
int64_t BBCClock(void);
uint8_t BBCReadChip(uint16_t a,int left);
void BBCWriteChip(uint16_t a,uint8_t d,int left);
//      bbc_run.c
bool BBCUpdate(void);                                                               // Run a frame, if it is time for one
void BBCSetSpeed(int times);                                                        // 0 is flat out
int BBCGetSpeed(void);
BBCSTATISTICS *BBCGetStatistics(void);
//      bbc_video.c
bool VIDInitialise(void);
bool VIDReady(void);
void VIDFlush(void);
void VIDRedraw(void);
void VIDLine(const BBCLINE *l);
//      bbc_keyboard.c
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
bool KEYIsDown(int key);                                                            // Its row is the top four bits, and its column the others
bool KEYAnyDown(int column);                                                        // in rows 1 to 7. -1 : any column
