// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_memory_local.h
//      Purpose :   The memory map's tables, for the two processors.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>

extern const uint8_t *bbcReadPage[2][256];                                          // 1 : for the MOS's screen code. NULL is the chips
extern uint8_t *bbcWritePage[2][256];
extern const uint8_t *bbcFetchPage[256];
void CPUReset6502(void);
int CPUExecute6502(int cycles);
