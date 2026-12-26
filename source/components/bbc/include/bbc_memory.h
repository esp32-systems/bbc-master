// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_memory.h
//      Purpose :   Memory, and the 65C12 that uses it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "cpu65c02.h"
#include "cpu6502.h"

#define BBC_RAM         (0x20000)                                                   // 128K : 32K main, 32K shadow and private, and four sideways banks
#define BBC_PRIVATE     (0x8000)                                                    // 4K that goes at $8000, then 8K for $C000
#define BBC_SHADOW      (0x8000)                                                    // Added to an address in the screen, for the shadow's ($B000 up)
#define BBC_SIDEWAYS    (0x10000)                                                   // Banks 4 to 7
#define BBC_ROM         (0x20000)                                                   // The MOS, then banks 9 to 15

typedef struct {
    uint8_t *ram;
    uint8_t romsel,acccon;
    bool isShadowShown;                                                             // The picture is the shadow screen
} BBCMEMORY;
extern BBCMEMORY bbcMemory;

bool MEMInitialise(void);
void MEMReset(int model,const uint8_t *mos,const uint8_t *const banks[16]);         // 16K each. NULL is empty, or RAM in the Master's 4 to 7
void MEMSetROMSEL(uint8_t d);
void MEMSetSpareRAM(bool on);                                                       // A B and B+ have RAM in sockets 4 to 7. From the next reset
bool MEMHasSpareRAM(void);
void MEMSetACCCON(uint8_t d);
uint8_t MEMPeek(uint16_t address);                                                  // As the CPU sees it, but not the chips
void MEMPoke(uint16_t address,uint8_t d);                                           // Only RAM
//
//      Whichever processor the model has.
//
extern M65STATE cpu6502;                                                            // The B's and B+'s. A Master's is c02
void CPUReset(void);
int CPUExecute(int cycles);
void CPUSetIRQ(bool asserted);
void CPUNMI(void);
void CPUStop(void);                                                                 // End CPUExecute() after this instruction
typedef struct { uint8_t *a,*x,*y,*s,*p;uint16_t *pc; } CPUREGISTERS;
const CPUREGISTERS *CPUGetRegisters(void);
