// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_run.c
//      Purpose :   Running the BBC in real time, or faster.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "common_module.h"
#include "bbc_machine.h"

#define SEEN_US         (16000)                                                     // Faster than real : drawn this often,
#define LATE_US         (40000)                                                     // and when late, this often
#define FRAME_US        (BBC_FRAME / 2)

static int speed = 1;
static uint64_t startTime = 0;                                                      // The next is due at the start,
static int64_t startClock = 0;                                                      // and as long after as the BBC's clock is after this
static BBCSTATISTICS statistics;

static void _StartAgain(void) { startTime = COMClockMicroseconds();startClock = BBCClock(); }

void BBCSetSpeed(int times) { speed = (times < 0) ? 0 : (times > BBC_MAX_SPEED) ? BBC_MAX_SPEED : times;_StartAgain(); }
int BBCGetSpeed(void) { return speed; }
BBCSTATISTICS *KEEPINRAM(BBCGetStatistics)(void) { return &statistics; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 */
bool BBCUpdate(void) {
    static uint64_t lastDrawn = 0;
    const uint64_t now = COMClockMicroseconds();
    bool draw = true;
    if (speed != 0) {
        uint64_t due = startTime + (BBCClock() - startClock) / (BBC_CLOCK / 1000000) / speed;
        if (now < due) return false;
        if (now - due > FRAME_US * 10) { _StartAgain();due = now; }                 // Far too late : start again from here.
        draw = now - due < FRAME_US || now - lastDrawn >= LATE_US;
    }
    if (speed != 1) draw = now - lastDrawn >= SEEN_US;
    if (!VIDReady()) draw = false;                                                  // The machine never waits for the picture.
    if (draw) { lastDrawn = now;statistics.drawn++; }
    BBCRunFrame(draw);
    statistics.frames++;
    statistics.busy += COMClockMicroseconds() - now;
    return true;
}
