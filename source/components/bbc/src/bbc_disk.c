// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_disk.c
//      Purpose :   The Master's disk drives, and the files that are disks.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A file has only the sectors. They are made into whole tracks, as the controller finds things by their marks.
//
//          .ssd .dsd       DFS : single density, 10 sectors of 256 bytes, numbered from 0
//          .adf .adl       ADFS : double density, 16 of them
//
//      With two sides (.dsd, .adl) the file has each track's two sides together. A .ssd can end early, and gets longer when more
//      of it is written.
//

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "common_module.h"
#include "storage_module.h"
#include "bbc_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define SECTOR_SIZE     (256)
#define SINGLE_SECTORS  (10)
#define DOUBLE_SECTORS  (16)
#define SINGLE_TRACK    (3125)
#define DOUBLE_TRACK    (6250)
#define MOST_DATA       (80 * 2 * DOUBLE_SECTORS * SECTOR_SIZE)
#define SAVE_AFTER      (BBC_CLOCK)

#define CONTROL         (0xFE24)
#define CONTROLLER      (0xFE28)
#define CONTROL_DRIVE_1 (0x02)
#define CONTROL_RUN     (0x04)
#define CONTROL_SIDE    (0x10)
#define CONTROL_SINGLE  (0x20)

static char where[BBC_DRIVES][FS_MAXFILENAMESIZE+1];
static int inFile[BBC_DRIVES];                                                      // How many tracks the file has, counting each side
static int64_t lastUsed = 0;
static uint8_t control = 0;

const char *DSKWhere(int drive) { return where[drive]; }

// *******************************************************************************************
//
//                                          Tracks
//
// *******************************************************************************************

static uint8_t *_Fill(uint8_t *p,uint8_t d,int count) { memset(p,d,count);return p + count; }

/**
 * @brief      End a block, with the CRC of it from its mark.
 */
static uint8_t *_EndBlock(const uint8_t *from,uint8_t *p) {
    uint16_t crc = 0xFFFF;
    for (;from < p;from++) {
        crc ^= *from << 8;
        for (int i = 0;i < 8;i++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
    *p++ = crc >> 8;*p++ = crc;
    return p;
}

static void _MakeTrack(uint8_t *to,const uint8_t *sectors,bool isSingle,int track,int side) {
    const uint8_t gap = isSingle ? 0xFF : 0x4E;
    const int count = isSingle ? SINGLE_SECTORS : DOUBLE_SECTORS,zeros = isSingle ? 6 : 12;
    uint8_t *p = _Fill(to,gap,isSingle ? 16 : 40),*from;
    for (int s = 0;s < count;s++) {
        p = _Fill(p,0,zeros);from = p;p = _Fill(p,0xA1,3);
        *p++ = 0xFE;*p++ = track;*p++ = side;*p++ = s;*p++ = 1;
        p = _EndBlock(from,p);
        p = _Fill(p,gap,isSingle ? 11 : 22);p = _Fill(p,0,zeros);from = p;p = _Fill(p,0xA1,3);
        *p++ = 0xFB;memcpy(p,sectors + s * SECTOR_SIZE,SECTOR_SIZE);
        p = _EndBlock(from,p + SECTOR_SIZE);
        p = _Fill(p,gap,isSingle ? 10 : 24);
    }
    _Fill(p,gap,to + (isSingle ? SINGLE_TRACK : DOUBLE_TRACK) - p);
}

/**
 * @brief      Get the sectors back from a track.
 */
static void _TakeTrack(uint8_t *sectors,const uint8_t *b,const FDCDISK *d) {
    const int count = d->isSingle ? SINGLE_SECTORS : DOUBLE_SECTORS;
    int sector = -1;
    memset(sectors,0,count * SECTOR_SIZE);
    for (int i = 0;i + 4 < d->trackSize;i++) {
        if (b[i] != 0xA1 || b[i + 1] != 0xA1 || b[i + 2] != 0xA1) continue;
        if (b[i + 3] == 0xFE && i + 6 < d->trackSize) { sector = b[i + 6];i += 7; }
        else if ((b[i + 3] == 0xFB || b[i + 3] == 0xF8) && sector >= 0 && sector < count && i + 4 + SECTOR_SIZE <= d->trackSize) {
            memcpy(sectors + sector * SECTOR_SIZE,b + i + 4,SECTOR_SIZE);
            i += 3 + SECTOR_SIZE;sector = -1;
        }
    }
}

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return malloc(size);
    #else
    return heap_caps_malloc(size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static uint8_t *_Track(const FDCDISK *d,int n) {                                    // The nth in the file
    return d->data + ((n % d->sides) * d->tracks + n / d->sides) * d->trackSize;
}

/**
 * @brief      Save the tracks that have been written to, and any before them that the file hasn't got.
 */
static void _Save(int drive) {
    FDCDISK *d = &bbc.fdc.disk[drive];
    if (d->data == NULL) return;
    const int all = d->tracks * d->sides,size = (d->isSingle ? SINGLE_SECTORS : DOUBLE_SECTORS) * SECTOR_SIZE;
    int last = -1;
    for (int i = 0;i < all;i++) if (d->isChanged[i % d->sides][i / d->sides]) last = i;
    if (last < 0) return;
    static uint8_t sectors[DOUBLE_SECTORS * SECTOR_SIZE];
    int32_t h = FSOpenMode(where[drive],FSMODE_READ | FSMODE_WRITE);
    if (h < 0) { h = FSOpenMode(where[drive],FSMODE_CREATE | FSMODE_WRITE);inFile[drive] = 0; }
    bool ok = h >= 0;
    for (int i = 0;i <= last && ok;i++) {
        if (i < inFile[drive] && !d->isChanged[i % d->sides][i / d->sides]) continue;
        _TakeTrack(sectors,_Track(d,i),d);
        ok = FSSeek(h,i * size) >= 0 && FSWrite(h,sectors,size) == size;
    }
    if (h >= 0) FSClose(h);
    if (ok && last >= inFile[drive]) inFile[drive] = last + 1;
    if (!ok) { LOG("Can't write to %s",where[drive]);d->isProtected = true; }
    memset(d->isChanged,0,sizeof(d->isChanged));
}

bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size) {
    FDCDISK *d = &bbc.fdc.disk[drive],new = { NULL };
    if (name[0] != '\0') {
        const char *type = strrchr(name,'.');
        if (type == NULL || size < SECTOR_SIZE * 2 || size > MOST_DATA) return false;
        const bool isDFS = strcasecmp(type,".ssd") == 0 || strcasecmp(type,".dsd") == 0;
        if (!isDFS && strcasecmp(type,".adf") != 0 && strcasecmp(type,".adl") != 0) return false;
        new.isSingle = isDFS;
        const int trackData = (isDFS ? SINGLE_SECTORS : DOUBLE_SECTORS) * SECTOR_SIZE;
        const bool isBoth = strcasecmp(type,".dsd") == 0 || strcasecmp(type,".adl") == 0 || (!isDFS && size > 80 * trackData);
        const int count = (size + trackData - 1) / trackData;
        new.sides = isBoth ? 2 : 1;
        new.tracks = (count <= 40 * new.sides && !isDFS) ? 40 : 80;                 // DFS says in its catalogue how many there are.
        if (count > new.tracks * new.sides) return false;
        new.trackSize = isDFS ? SINGLE_TRACK : DOUBLE_TRACK;
        new.data = _Allocate(new.sides * new.tracks * new.trackSize);
        uint8_t *sectors = calloc(1,DOUBLE_SECTORS * SECTOR_SIZE);
        if (new.data == NULL || sectors == NULL) { free(new.data);free(sectors);return false; }
        for (int i = 0;i < new.tracks * new.sides;i++) {
            const int at = i * trackData,left = (at < size) ? size - at : 0,part = (left < trackData) ? left : trackData;
            memset(sectors,0,trackData);
            if (part > 0) memcpy(sectors,data + at,part);
            _MakeTrack(_Track(&new,i),sectors,isDFS,i / new.sides,i % new.sides);
        }
        free(sectors);
    }
    _Save(drive);
    if (FDCIsBusy(&bbc.fdc)) FDCWrite(&bbc.fdc,0,0xD0,BBCClock() / 2);              // (It has a pointer to the old one.)
    free(d->data);
    *d = new;
    inFile[drive] = size / ((new.isSingle ? SINGLE_SECTORS : DOUBLE_SECTORS) * SECTOR_SIZE);
    snprintf(where[drive],sizeof(where[drive]),"%s",name);
    return true;
}

bool DSKInsert(int drive,const char *name) {
    if (name[0] == '\0') return DSKInsertData(drive,"",NULL,0);
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= MOST_DATA) ? _Allocate(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size;
    FSClose(h);
    const bool isIn = ok && DSKInsertData(drive,name,data,size);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) bbc.fdc.disk[drive].isProtected = true;
    return isIn;
}

#define NEW_SECTORS     (800)                                                       // 80 tracks of one side

/**
 * @brief      Make an empty disk's file : DFS's catalogue, with only how many sectors there are.
 */
bool DSKCreate(const char *name) {
    uint8_t *track = calloc(1,SINGLE_SECTORS * SECTOR_SIZE);
    int32_t h = (STGIsAvailable() && track != NULL) ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0;
    for (int i = 0;i < NEW_SECTORS / SINGLE_SECTORS && ok;i++) {
        if (i == 0) { track[SECTOR_SIZE + 6] = NEW_SECTORS >> 8;track[SECTOR_SIZE + 7] = NEW_SECTORS & 0xFF; }
        ok = FSWrite(h,track,SINGLE_SECTORS * SECTOR_SIZE) == SINGLE_SECTORS * SECTOR_SIZE;
        if (i == 0) memset(track,0,SINGLE_SECTORS * SECTOR_SIZE);
    }
    free(track);
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    return ok;
}

void DSKUpdate(void) {
    if (FDCIsBusy(&bbc.fdc)) lastUsed = BBCClock();
    if (lastUsed == 0 || BBCClock() - lastUsed < SAVE_AFTER) return;
    lastUsed = 0;
    for (int i = 0;i < BBC_DRIVES;i++) _Save(i);
}

// *******************************************************************************************
//
//                                         Registers
//
// *******************************************************************************************

void DSKReset(void) {
    for (int i = 0;i < BBC_DRIVES;i++) _Save(i);
    bbc.fdc.is1770 = true;
    FDCReset(&bbc.fdc);
    control = 0;
}

uint8_t KEEPINRAM(DSKRead)(uint16_t a,int64_t now) {
    return (a < CONTROLLER) ? control : FDCRead(&bbc.fdc,a & 3,now / 2);
}

void KEEPINRAM(DSKWrite)(uint16_t a,uint8_t d,int64_t now) {
    FDC *f = &bbc.fdc;
    if (a >= CONTROLLER) { FDCWrite(f,a & 3,d,now / 2);return; }
    FDCRun(f,now / 2);
    if ((control & CONTROL_RUN) && !(d & CONTROL_RUN)) FDCReset(f);
    control = d;
    f->drive = (d & CONTROL_DRIVE_1) ? 1 : 0;f->side = (d & CONTROL_SIDE) ? 1 : 0;f->isSingle = (d & CONTROL_SINGLE) != 0;
}
