// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_memory.c
//      Purpose :   The Master's memory, and the 65C12 that uses it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There is a pointer for each page of 256 bytes, to read and to write. NULL is the chips, at $FC00 to $FEFF.
//
//      The MOS's screen code can use the shadow screen while everything else uses main memory, so there are two sets : one for
//      instructions that are in $C000 to $DFFF.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "bbc_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define PAGES           (256)
#define SCREEN          (0x30)                                                      // Pages
#define SIDEWAYS        (0x80)
#define MOS             (0xC0)
#define MOS_PRIVATE_END (0xE0)
#define CHIPS           (0xFC)
#define CHIPS_END       (0xFF)

#define SEL_PRIVATE     (0x80)                                                      // ROMSEL
#define ACC_MOS_SHADOW  (0x02)                                                      // ACCCON
#define ACC_SHADOW      (0x04)
#define ACC_PRIVATE     (0x08)

BBCMEMORY bbcMemory;
static const uint8_t *readPage[2][PAGES];                                           // 1 : for the MOS's screen code
static uint8_t *writePage[2][PAGES];
static const uint8_t *fetchPage[PAGES];
static uint8_t nowhere[PAGES],nothing[PAGES];
static const uint8_t *rom;

bool MEMInitialise(void) {
    memset(nothing,0xFF,sizeof(nothing));
    #ifdef RUNTIME
    bbcMemory.ram = calloc(1,BBC_RAM);
    #else
    bbcMemory.ram = heap_caps_calloc(1,BBC_RAM,MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    if (bbcMemory.ram == NULL) bbcMemory.ram = heap_caps_calloc(1,BBC_RAM,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
    return bbcMemory.ram != NULL;
}

static void _Set(int set,int page,const uint8_t *read,uint8_t *write) { readPage[set][page] = read;writePage[set][page] = write; }

static void _MapScreen(void) {
    const uint8_t a = bbcMemory.acccon;
    for (int p = SCREEN;p < SIDEWAYS;p++) {
        uint8_t *mainRAM = bbcMemory.ram + p * 256,*shadow = mainRAM + BBC_SHADOW;
        uint8_t *all = (a & ACC_SHADOW) ? shadow : mainRAM,*screen = (a & ACC_MOS_SHADOW) ? shadow : all;
        _Set(0,p,all,all);
        _Set(1,p,screen,screen);
        fetchPage[p] = all;
    }
}

static void _MapSideways(void) {
    const int bank = bbcMemory.romsel & 15;
    for (int s = 0;s < 2;s++) {
        for (int p = SIDEWAYS;p < MOS;p++) {
            const int at = (p - SIDEWAYS) * 256;
            uint8_t *ram = NULL;
            const uint8_t *read = nothing;
            if ((bbcMemory.romsel & SEL_PRIVATE) && p < SIDEWAYS + 16) ram = bbcMemory.ram + BBC_PRIVATE + at;
            else if (bank >= 4 && bank < 8) ram = bbcMemory.ram + BBC_SIDEWAYS + (bank - 4) * 0x4000 + at;
            else if (bank > 8) read = rom + (bank - 8) * 0x4000 + at;
            _Set(s,p,ram ? ram : read,ram ? ram : nowhere);
            fetchPage[p] = readPage[s][p];
        }
    }
}

static void _MapMOS(void) {
    const bool isPrivate = bbcMemory.acccon & ACC_PRIVATE;
    for (int s = 0;s < 2;s++) {
        for (int p = MOS;p < PAGES;p++) {
            const uint8_t *read = rom + (p - MOS) * 256;
            uint8_t *write = nowhere;
            if (isPrivate && p < MOS_PRIVATE_END) read = write = bbcMemory.ram + BBC_PRIVATE + 0x1000 + (p - MOS) * 256;
            fetchPage[p] = read;
            if (p >= CHIPS && p < CHIPS_END) { read = NULL;write = NULL; }
            _Set(s,p,read,write);
        }
    }
}

void KEEPINRAM(MEMSetROMSEL)(uint8_t d) { if (d != bbcMemory.romsel) { bbcMemory.romsel = d;_MapSideways(); } }

void KEEPINRAM(MEMSetACCCON)(uint8_t d) {
    const uint8_t changed = bbcMemory.acccon ^ d;
    bbcMemory.acccon = d;
    if (changed & (ACC_SHADOW | ACC_MOS_SHADOW)) _MapScreen();
    if (changed & ACC_PRIVATE) _MapMOS();
}

void MEMReset(const uint8_t *image) {
    rom = image;
    memset(bbcMemory.ram,0,BBC_RAM);
    bbcMemory.romsel = bbcMemory.acccon = 0;
    for (int s = 0;s < 2;s++) for (int p = 0;p < SCREEN;p++) _Set(s,p,bbcMemory.ram + p * 256,bbcMemory.ram + p * 256);
    for (int p = 0;p < SCREEN;p++) fetchPage[p] = bbcMemory.ram + p * 256;
    _MapScreen();_MapSideways();_MapMOS();
}

uint8_t MEMPeek(uint16_t a) { return fetchPage[a >> 8][a & 0xFF]; }

void MEMPoke(uint16_t a,uint8_t d) { uint8_t *p = writePage[0][a >> 8];if (p != NULL) p[a & 0xFF] = d; }

// *******************************************************************************************
//
//                                         The 65C12
//
// *******************************************************************************************

#define IS_MOS(pc)      (((pc) & 0xE000) == 0xC000 && !(bbcMemory.acccon & ACC_PRIVATE))

//
//      A slow chip stops it for a cycle or two, which are taken from the cycles it has left.
//
#define C02_READ(a)             MEMPeek(a)
#define C02_WRITE(a,d)          { }
#define C02_FETCH(a)            (fetchPage[((uint16_t)(a)) >> 8][(a) & 0xFF])
#define C02_READ_AT(a,left)     ({ const uint16_t _a = (a);const uint8_t *_p = readPage[IS_MOS(pc)][_a >> 8];uint8_t _v; \
                                   if (__builtin_expect(_p == NULL,0)) { _v = BBCReadChip(_a,left);left -= bbcSlow; }   \
                                   else _v = _p[_a & 0xFF];                                                             \
                                   _v; })
#define C02_WRITE_AT(a,d,left)  ({ const uint16_t _a = (a);const uint8_t _d = (d);uint8_t *_p = writePage[IS_MOS(pc)][_a >> 8]; \
                                   if (__builtin_expect(_p == NULL,0)) { BBCWriteChip(_a,_d,left);left -= bbcSlow; }    \
                                   else _p[_a & 0xFF] = _d; })
#include "c02_execute.h"
