// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_video.c
//      Purpose :   The BBC's picture, on the display.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Core 0 queues each line that the video ULA has drawn, as a byte for each pixel of mode 0. Core 1 makes them the
//      display's. The PC does it at once. A line the same as it was in the last frame isn't drawn.
//
//      Two of mode 0's pixels are three of the display's, and one of teletext's is two. Two lines are five. So the MOS's 640 x 256
//      is 960 x 640, and there are 96 more each side, and 40 above and below.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "bbc_machine.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define WIDTH           (ULA_PIXELS * 3 / 2)
#define LEFT            ((DSP_WIDTH - WIDTH) / 2 * DSP_BYTES_PER_PIXEL)

#define TURN(x,n)       (((x) << (n)) | ((x) >> (32 - (n))))                        // A multiply only changes the bits above it

static volatile bool redraw = true;                                                 // The next frame, all of it
static struct { uint32_t a,b; } seen[BBC_LINES];                                    // A checksum of each line that is there
static const uint32_t colours[8] = { 0x000000,0xFF0000,0x00FF00,0xFFFF00,0x0000FF,0xFF00FF,0x00FFFF,0xFFFFFF };

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

/**
 * @brief      Is it to be drawn ? Not if it is what is there already. It is known by a checksum, in memory on the chip : on the
 *             board, copying the line to the queue takes several times as long as making that.
 */
static bool KEEPINRAM(_IsWanted)(int line,bool isTeletext,const uint8_t *pixels) {
    static bool all = false;
    if (line == 0) { all = redraw;redraw = false; }
    uint32_t a = isTeletext,b = 1;
    const uint32_t *p = (const uint32_t *)pixels;
    _Static_assert(ULA_PIXELS % 4 == 0,"They are words");
    for (int i = 0;i < ULA_PIXELS / 4;i++) { a = TURN(a ^ p[i],13) * 0x9E3779B1u;b = TURN(b ^ p[i],17) * 0x85EBCA6Bu; }
    if (!all && seen[line].a == a && seen[line].b == b) return false;
    seen[line].a = a;seen[line].b = b;
    return true;
}

/**
 * @brief      Draw a line. Four pixels of the display are three words.
 */
static void KEEPINRAM(_Do)(const BBCLINE *l) {
    uint8_t *buffer = DSPRowBuffer();
    uint32_t *to = (uint32_t *)(buffer + LEFT);
    const uint8_t *p = l->pixels;
    for (int x = 0;x < WIDTH;x += 12,to += 9) {
        uint32_t o[12];
        if (l->isTeletext) { for (int i = 0;i < 12;i += 2) o[i] = o[i+1] = colours[*p++]; }
        else for (int i = 0;i < 12;i += 3,p += 2) { o[i] = colours[p[0]];o[i+2] = colours[p[1]];o[i+1] = ((o[i] >> 1) & 0x7F7F7F) + ((o[i+2] >> 1) & 0x7F7F7F);if (p[0] == p[1]) o[i+1] = o[i]; }
        for (int i = 0;i < 3;i++) {
            const uint32_t a = o[i*4],b = o[i*4+1],c = o[i*4+2],d = o[i*4+3];
            to[i*3] = a | (b << 24);to[i*3+1] = (b >> 8) | (c << 16);to[i*3+2] = (c >> 16) | (d << 8);
        }
    }
    const int top = l->line * 5 / 2;
    DSPRowOutput(buffer,LEFT,WIDTH * DSP_BYTES_PER_PIXEL,top,(l->line + 1) * 5 / 2 - top);
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
void VIDLine(int line,bool isTeletext,const uint8_t *pixels) {
    static BBCLINE l;
    if (!_IsWanted(line,isTeletext,pixels)) return;
    l.line = line;l.isTeletext = isTeletext;
    memcpy(l.pixels,pixels,sizeof(l.pixels));
    _Do(&l);
}
bool VIDReady(void) { return true; }
void VIDFlush(void) { }
void VIDFrame(void) { }

#else

#define JOBS            (256)                                                       // More than a frame, and a power of 2
#define MOST_LEFT       (64)                                                        // Of the last frame, for another to be drawn
#define WAKE_AT         (8)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static BBCLINE *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

void KEEPINRAM(VIDLine)(int line,bool isTeletext,const uint8_t *pixels) {
    if (!_IsWanted(line,isTeletext,pixels)) return;
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    BBCLINE *l = &jobs[added % JOBS];
    l->line = line;l->isTeletext = isTeletext;
    memcpy(l->pixels,pixels,sizeof(l->pixels));
    SET(added,added + 1);
    if (added - GET(taken) >= WAKE_AT) _Wake();
}

/**
 * @brief      The end of a frame : draw what is left. One that is cut short has no last line to wake the task.
 */
void KEEPINRAM(VIDFrame)(void) { if (GET(taken) != added) _Wake(); }

/**
 * @return     true if another frame can be drawn, as nearly all of the last one is.
 */
bool KEEPINRAM(VIDReady)(void) { return added - GET(taken) < MOST_LEFT; }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (GET(taken) != added) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(BBCLINE),false);
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

bool VIDInitialise(void) { return _QueueInitialise(); }


void VIDRedraw(void) { redraw = true; }
