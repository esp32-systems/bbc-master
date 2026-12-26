// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_inflate.h
//      Purpose :   Inflate, for gzip files.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

int ARCInflate(const uint8_t *in,uint32_t inSize,uint8_t *out,uint32_t outSize);    // Bytes made, or -1 if it is damaged
uint8_t *ARCUnzip(const uint8_t *gz,uint32_t size,uint32_t *outSize);               // A gzip file's, malloced. NULL if it can't be
