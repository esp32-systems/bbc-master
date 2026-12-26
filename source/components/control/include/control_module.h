// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control_module.h
//      Purpose :   Control of the BBC from the PC, over the serial link, interface.
//      Date :      11th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "common_module.h"

void CTLUpdate(void);                                                               // Do any commands that have come.
void CTLSetWaiting(bool on);                                                        // There is no machine yet : only files, and pictures
void CTLSetRestart(void (*handler)(int how));                                       // For RESET : 0 only that, 1 the disk, 2 the tape
