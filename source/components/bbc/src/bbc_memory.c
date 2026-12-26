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
#include "bbc_memory_local.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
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
#define BPLUS_SHADOW    (0x80)                                                      // The B+'s ACCCON : show the shadow screen, and its MOS uses it
#define ACC_SHOWN       (0x01)
#define ACC_MOS_SHADOW  (0x02)                                                      // ACCCON
#define ACC_SHADOW      (0x04)
#define ACC_PRIVATE     (0x08)

BBCMEMORY bbcMemory;
const uint8_t *bbcReadPage[2][256];                                                 // 1 : for the MOS's screen code
uint8_t *bbcWritePage[2][256];
const uint8_t *bbcFetchPage[256];
static uint8_t nowhere[PAGES],nothing[PAGES];
static const uint8_t *mos,*banks[16];
static int model;
static bool hasSpareRAM = true;                                                     // In a B's or B+'s spare sockets, 4 to 7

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

static void _Set(int set,int page,const uint8_t *read,uint8_t *write) { bbcReadPage[set][page] = read;bbcWritePage[set][page] = write; }

static void _MapScreen(void) {
    const uint8_t b = bbcMemory.acccon;
    const uint8_t a = (model == MODEL_MASTER) ? b : (model == MODEL_BPLUS && (b & BPLUS_SHADOW)) ? ACC_MOS_SHADOW | ACC_SHOWN : 0; // As the Master would have it
    bbcMemory.isShadowShown = a & ACC_SHOWN;
    for (int p = SCREEN;p < SIDEWAYS;p++) {
        uint8_t *mainRAM = bbcMemory.ram + p * 256,*shadow = mainRAM + BBC_SHADOW;
        uint8_t *all = (a & ACC_SHADOW) ? shadow : mainRAM,*screen = (a & ACC_MOS_SHADOW) ? shadow : all;
        _Set(0,p,all,all);
        _Set(1,p,screen,screen);
        bbcFetchPage[p] = all;
    }
}

static void _MapSideways(void) {
    const int bank = bbcMemory.romsel & 15,privatePages = (model == MODEL_MASTER) ? 16 : (model == MODEL_BPLUS) ? 48 : 0;
    for (int s = 0;s < 2;s++) {
        for (int p = SIDEWAYS;p < MOS;p++) {
            const int at = (p - SIDEWAYS) * 256;
            uint8_t *ram = NULL;
            const uint8_t *read = nothing;
            if ((bbcMemory.romsel & SEL_PRIVATE) && p < SIDEWAYS + privatePages) ram = bbcMemory.ram + BBC_PRIVATE + at;
            else if ((model == MODEL_MASTER || hasSpareRAM) && bank >= 4 && bank < 8) ram = bbcMemory.ram + BBC_SIDEWAYS + (bank - 4) * 0x4000 + at;
            else if (banks[bank] != NULL) read = banks[bank] + at;
            _Set(s,p,ram ? ram : read,ram ? ram : nowhere);
            bbcFetchPage[p] = bbcReadPage[s][p];
        }
    }
}

static void _MapMOS(void) {
    const bool isPrivate = model == MODEL_MASTER && (bbcMemory.acccon & ACC_PRIVATE);
    for (int s = 0;s < 2;s++) {
        for (int p = MOS;p < PAGES;p++) {
            const uint8_t *read = mos + (p - MOS) * 256;
            uint8_t *write = nowhere;
            if (isPrivate && p < MOS_PRIVATE_END) read = write = bbcMemory.ram + BBC_PRIVATE + 0x1000 + (p - MOS) * 256;
            bbcFetchPage[p] = read;
            if (p >= CHIPS && p < CHIPS_END) { read = NULL;write = NULL; }
            _Set(s,p,read,write);
        }
    }
}

void KEEPINRAM(MEMSetROMSEL)(uint8_t d) { if (d != bbcMemory.romsel) { bbcMemory.romsel = d;_MapSideways(); } }

void KEEPINRAM(MEMSetACCCON)(uint8_t d) {
    const uint8_t changed = bbcMemory.acccon ^ d;
    bbcMemory.acccon = d;
    if (changed & (BPLUS_SHADOW | ACC_SHOWN | ACC_SHADOW | ACC_MOS_SHADOW)) _MapScreen();
    if (changed & ACC_PRIVATE) _MapMOS();
}

void MEMSetSpareRAM(bool on) { hasSpareRAM = on; }
bool MEMHasSpareRAM(void) { return hasSpareRAM; }

void MEMReset(int which,const uint8_t *theMOS,const uint8_t *const theBanks[16]) {
    model = which;mos = theMOS;
    memcpy(banks,theBanks,sizeof(banks));
    memset(bbcMemory.ram,0,BBC_RAM);
    bbcMemory.romsel = bbcMemory.acccon = 0;
    for (int s = 0;s < 2;s++) for (int p = 0;p < SCREEN;p++) _Set(s,p,bbcMemory.ram + p * 256,bbcMemory.ram + p * 256);
    for (int p = 0;p < SCREEN;p++) bbcFetchPage[p] = bbcMemory.ram + p * 256;
    _MapScreen();_MapSideways();_MapMOS();
}

uint8_t MEMPeek(uint16_t a) { return bbcFetchPage[a >> 8][a & 0xFF]; }

void MEMPoke(uint16_t a,uint8_t d) { uint8_t *p = bbcWritePage[0][a >> 8];if (p != NULL) p[a & 0xFF] = d; }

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
#define C02_FETCH(a)            (bbcFetchPage[((uint16_t)(a)) >> 8][(a) & 0xFF])
#define C02_READ_AT(a,left)     ({ const uint16_t _a = (a);const uint8_t *_p = bbcReadPage[IS_MOS(pc)][_a >> 8];uint8_t _v; \
                                   if (__builtin_expect(_p == NULL,0)) { _v = BBCReadChip(_a,left);left -= bbcSlow; }   \
                                   else _v = _p[_a & 0xFF];                                                             \
                                   _v; })
#define C02_WRITE_AT(a,d,left)  ({ const uint16_t _a = (a);const uint8_t _d = (d);uint8_t *_p = bbcWritePage[IS_MOS(pc)][_a >> 8]; \
                                   if (__builtin_expect(_p == NULL,0)) { BBCWriteChip(_a,_d,left);left -= bbcSlow; }    \
                                   else _p[_a & 0xFF] = _d; })
#include "c02_execute.h"

// *******************************************************************************************
//
//                                      Which processor
//
// *******************************************************************************************

#ifdef CPU_DEBUGGER
static const DBGCPU forMaster = {
    .a = &c02.a,.x = &c02.x,.y = &c02.y,.s = &c02.s,.p = &c02.p,.pc = &c02.pc,.lines = &c02.lines,.breakAddress = c02.breakAddress,
    .breakHit = &c02.breakHit,.held = &c02.held,.isStopped = &c02.stopped,.lineBreak = C02_LINE_BREAK,.lineIRQ = C02_LINE_IRQ,
    .execute = C02Execute,.disassemble = C02Disassemble
},forOthers = {
    .a = &cpu6502.a,.x = &cpu6502.x,.y = &cpu6502.y,.s = &cpu6502.s,.p = &cpu6502.p,.pc = &cpu6502.pc,.lines = &cpu6502.lines,
    .breakAddress = cpu6502.breakAddress,.breakHit = &cpu6502.breakHit,.held = &cpu6502.held,.isStopped = &cpu6502.jammed,
    .lineBreak = M65_LINE_BREAK,.lineIRQ = M65_LINE_IRQ,.execute = CPUExecute6502,.disassemble = M65Disassemble
};
int KEEPINRAM(CPUExecute)(int cycles) { return DBGExecute(cycles); }
#else
int KEEPINRAM(CPUExecute)(int cycles) { return (model == MODEL_MASTER) ? C02Execute(cycles) : CPUExecute6502(cycles); }
#endif

void CPUReset(void) {
    if (model == MODEL_MASTER) C02Reset(); else CPUReset6502();
    #ifdef CPU_DEBUGGER
    DBGSetCPU((model == MODEL_MASTER) ? &forMaster : &forOthers);
    #endif
}
void KEEPINRAM(CPUSetIRQ)(bool asserted) { if (model == MODEL_MASTER) C02SetIRQ(asserted); else M65SetIRQ(&cpu6502,asserted); }
void KEEPINRAM(CPUNMI)(void) { if (model == MODEL_MASTER) C02NMI(); else M65NMI(&cpu6502); }
void KEEPINRAM(CPUStop)(void) { if (model == MODEL_MASTER) C02StopExecution(); else M65Stop(&cpu6502); }

const CPUREGISTERS *CPUGetRegisters(void) {
    static const CPUREGISTERS master = { &c02.a,&c02.x,&c02.y,&c02.s,&c02.p,&c02.pc },others = { &cpu6502.a,&cpu6502.x,&cpu6502.y,&cpu6502.s,&cpu6502.p,&cpu6502.pc };
    return (model == MODEL_MASTER) ? &master : &others;
}
