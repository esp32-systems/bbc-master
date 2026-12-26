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

#include "storage_module.h"
#include "common_module.h"
#include "bbc_machine.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define SEEN_US         (16000)                                                     // Faster than real : drawn this often,
#define LATE_US         (40000)                                                     // and when late, this often
#define FRAME_US        (BBC_FRAME / 2)
#define TURBO_PERCENT   (95)                                                        // Of a frame, for turbo. The rest is USB and so on

static int speed = 1;
static bool paused = false,drawNext = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static uint64_t startTime = 0;                                                      // The next is due at the start,
static int64_t startClock = 0;                                                      // and as long after as the BBC's clock is after this
static BBCSTATISTICS statistics;

static void _StartAgain(void) { startTime = COMClockMicroseconds();startClock = BBCClock(); }

void BBCSetSpeed(int times) { speed = (times < 0) ? 0 : (times > BBC_MAX_SPEED) ? BBC_MAX_SPEED : times;_StartAgain(); }
int BBCGetSpeed(void) { return speed; }
void BBCPause(bool on) { paused = on;framesLeft = 0;_StartAgain(); }
bool BBCIsPaused(void) { return paused; }
void BBCRunFrames(uint32_t frames) { BBCPause(true);framesLeft = frames; }
uint32_t BBCFramesLeft(void) { return framesLeft; }
void BBCDrawNextFrame(void) { drawNext = true;VIDRedraw(); }
BBCSTATISTICS *KEEPINRAM(BBCGetStatistics)(void) { return &statistics; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 */
bool BBCUpdate(void) {
    static uint64_t lastDrawn = 0;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    bool draw = true;
    static bool wasFast = false;
    const bool isFast = TAPIsFast() && TAPIsTurning();                              // While a tape turns, it is flat out.
    if (wasFast && !isFast) _StartAgain();
    wasFast = isFast;
    const int speedNow = isFast ? 0 : speed;
    if (speedNow != 0) {
        uint64_t due = startTime + (BBCClock() - startClock) / (BBC_CLOCK / 1000000) / speedNow;
        if (now < due) return false;
        if (now - due > FRAME_US * 10) { _StartAgain();due = now; }                 // Far too late : start again from here.
        draw = now - due < FRAME_US || now - lastDrawn >= LATE_US;
    }
    if (speedNow != 1) draw = now - lastDrawn >= SEEN_US;
    if (!VIDReady()) draw = false;                                                  // The machine never waits for the picture.
    if (drawNext) { drawNext = false;draw = true; }
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;                                                 // Don't draw over its screen.
    const bool isShowing = DBGIsShowing();
    if (isShowing) draw = false; else if (wasShowing) VIDRedraw();
    wasShowing = isShowing;
    #endif
    if (draw) { lastDrawn = now;statistics.drawn++; }
    BBCRunFrame(draw);
    if (TAPIsTurning() || FDCIsBusy(&bbc.fdc)) STGLoading();                        // Flash the LED
    statistics.frames++;
    if (framesLeft != 0) framesLeft--;
    const int taken = COMClockMicroseconds() - now;
    statistics.busy += taken;
    if (speedNow != 0) BBCAdjustTurbo(taken,FRAME_US / speedNow * TURBO_PERCENT / 100);
    return true;
}
