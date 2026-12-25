// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_6502.c
//      Purpose :   The Model B's and B+'s 6502.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "common_module.h"
#include "bbc_machine.h"
#include "bbc_memory_local.h"

M65STATE cpu6502;

#define AFTER           (4)                                                         // BBCReadChip() wants what was left before the instruction, and thinks that it is used 3 cycles into it.
//
//      The B+'s shadow screen is used by its MOS, and by what is in the last 4K of its private RAM.
//
#define IS_MOS(pc)      (((pc) & 0xE000) == 0xC000 || (((pc) & 0xF000) == 0xA000 && (bbcMemory.romsel & 0x80)))

static __attribute__((noinline)) uint8_t KEEPINRAM(_ReadChip)(uint16_t a,int left) { return BBCReadChip(a,left + AFTER); }
static __attribute__((noinline)) void KEEPINRAM(_WriteChip)(uint16_t a,uint8_t d,int left) { BBCWriteChip(a,d,left + AFTER); }

#define M65_PLACE(f)            f                                                   // Not in internal RAM : the other CPU fills it.
#define M65_CPU                 cpu6502
#define M65_NAME(n)             CPU##n##6502
#define M65_FETCH(a)            (bbcFetchPage[((uint16_t)(a)) >> 8][(a) & 0xFF])
#define M65_READ(a,left)        ({ const uint16_t _a = (a);const uint8_t *_p = bbcReadPage[IS_MOS(pc)][_a >> 8];uint8_t _v; \
                                   if (__builtin_expect(_p == NULL,0)) { _v = _ReadChip(_a,left);opCycles += bbcSlow; } \
                                   else _v = _p[_a & 0xFF];                                                             \
                                   _v; })
#define M65_WRITE(a,d,left)     ({ const uint16_t _a = (a);const uint8_t _d = (d);uint8_t *_p = bbcWritePage[IS_MOS(pc)][_a >> 8]; \
                                   if (__builtin_expect(_p == NULL,0)) { _WriteChip(_a,_d,left);opCycles += bbcSlow; } \
                                   else _p[_a & 0xFF] = _d; })
#include "m65_execute.h"
