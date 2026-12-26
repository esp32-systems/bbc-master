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
#include "wd1793_module.h"
#include "roms_module.h"

#define BBC_CLOCK       (2000000)
#define BBC_LINES       (288)                                                       // Shown
#define BBC_FRAME       (312 * 128)                                                 // Cycles, usually
#define BBC_MAX_SPEED   (16)
#define BBC_DRIVES      (2)
#define BBC_SETTINGS    (50)

typedef enum { MODEL_MASTER,MODEL_B,MODEL_BPLUS,MODELS } BBCMODEL;
typedef enum { ROM_FONT,ROM_MASTER,ROM_B_MOS,ROM_B_BASIC,ROM_BPLUS,ROM_DFS,BBC_ROMS } BBCROM;                               // In the order that BBCSetROMs() has them

typedef struct {
    CRTC crtc;
    VIDPROC ula;
    VIA system,user;
    FDC fdc;
    int model;                                                                      // What it is now. BBCGetModel() is what it will be
    struct { uint8_t control;uint16_t value;int64_t done; } adc;                    // The joysticks' converter (uPD7002)
    uint8_t latch;                                                                  // The system VIA's eight outputs (IC32)
    uint8_t clock[64],clockAt;                                                      // The 146818 : ten of time, four of control, then 50 of settings
} BBC;
extern BBC bbc;
extern int bbcSlow;                                                                 // What the last chip that was used cost

typedef struct { uint16_t line;bool isTeletext;uint8_t pixels[ULA_PIXELS] __attribute__((aligned(8))); } BBCLINE;
typedef struct { uint64_t cycles,busy;uint32_t frames,drawn; } BBCSTATISTICS;

bool BBCInitialise(void);
void BBCSetROMs(const ROMFILE *roms);
void BBCSetModel(int model);                                                        // From the next reset
int BBCGetModel(void);
const char *BBCModelName(int model);
const char *BBCMissingROMs(int model);                                              // The files that it can't start without, or ""
void BBCSetStick(int n,int x,int y,bool isPressed);                                 // A joystick : -1 to 1, right and down
void BBCHoldStick(int n,int bits);                                                  // 1 up, 2 down, 4 left, 8 right, 16 fire, as well as the real one
void BBCReset(void);                                                                // Turn it off, and on
void BBCPressBreak(void);
void BBCSetSettings(const uint8_t *from,int count);                                 // What *CONFIGURE changes, which its battery keeps
const uint8_t *BBCGetSettings(void);                                                // BBC_SETTINGS of them
void BBCSetDFS(bool on);                                                            // Without a B's disk ROM, there is more memory. From the next reset
void BBCSetTurbo(bool on);                                                          // The CPU as fast as it will go, and nothing else faster
bool BBCGetTurbo(void);
void BBCAdjustTurbo(int taken,int most);
void BBCRunFrame(bool draw);
int64_t BBCClock(void);
uint8_t BBCReadChip(uint16_t a,int left);
void BBCWriteChip(uint16_t a,uint8_t d,int left);
//      bbc_run.c
bool BBCUpdate(void);                                                               // Run a frame, if it is time for one
void BBCSetSpeed(int times);                                                        // 0 is flat out
int BBCGetSpeed(void);
void BBCPause(bool on);
bool BBCIsPaused(void);
void BBCRunFrames(uint32_t frames);                                                 // then pause
uint32_t BBCFramesLeft(void);
void BBCDrawNextFrame(void);                                                        // All of it, whatever else is going on
BBCSTATISTICS *BBCGetStatistics(void);
//      bbc_video.c
bool VIDInitialise(void);
bool VIDReady(void);
void VIDFlush(void);
void VIDFrame(void);                                                                // One has ended
void VIDRedraw(void);
void VIDLine(int line,bool isTeletext,const uint8_t *pixels);
//      bbc_keyboard.c
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
bool KEYIsDown(int key);                                                            // Its row is the top four bits, and its column the others
void KEYHoldShift(int frames);                                                      // As it starts, for a disk to start itself
bool KEYAnyDown(int column);                                                        // in rows 1 to 7. -1 : any column
//      bbc_disk.c
bool DSKInsert(int drive,const char *name);                                         // .ssd, .dsd, .adf or .adl on the storage, or "" for none
bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size);        // Or one that has been read. It is saved there, if it is written to
bool DSKCreate(const char *name);                                                   // Make an empty one's file : .ssd, 200K
const char *DSKWhere(int drive);
void DSKReset(void);
void DSKUpdate(void);                                                               // Save what was written, when it is quiet. Call it each frame
uint8_t DSKRead(uint16_t a,int64_t now);                                            // $FE24-$FE2F
void DSKWrite(uint16_t a,uint8_t d,int64_t now);
//      bbc_serial.c
uint8_t SERRead(int reg,int64_t now);                                               // The 6850 : 0 its status, 1 a byte
void SERWrite(int reg,uint8_t d,int64_t now);                                       // 8 is the serial ULA
void SERRun(int64_t now);
int64_t SERNext(void);
bool SERInterrupt(void);
void SERReset(int64_t now);
bool TAPInsert(const char *name);                                                   // .uef on the storage, or "" for none
bool TAPInsertData(const char *name,const uint8_t *data,int size);                  // Or one that has been read
bool TAPCreate(const char *name);                                                   // Make an empty one's file
const char *TAPWhere(void);
const char *TAPCommand(void);                                                       // What to type to start it
int TAPPercent(void);                                                               // How far through it is
void TAPRewind(void);
bool TAPIsTurning(void);                                                            // The motor is on, and it is not at its end
bool TAPIsFast(void);                                                               // The BBC is run flat out while it turns
void TAPSetFast(bool on);
void TAPUpdate(void);                                                               // Save what was recorded. Call it each frame
void TAPFlush(void);                                                                // Stop it, and save it now
