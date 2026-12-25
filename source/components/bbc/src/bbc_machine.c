// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_machine.c
//      Purpose :   The BBC : its chips' addresses, interrupts, reset, and a frame.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It is run a line at a time, in cycles of 2MHz. In a line, the 65C12 is run up to the next time a VIA could interrupt.
//      The picture is drawn as far as it has got whenever the video ULA or 6845 is written to, and at the end of the line.
//
//      A frame is from one vertical sync to the next, wherever the 6845 has put it.
//

#include <string.h>
#include "common_module.h"
#include "bbc_machine.h"
#include "psg_module.h"

#define FIRST_LINE      (24)                                                        // Shown, after vertical sync
#define MOST_LINES      (400)                                                       // If there is no sync
#define FEWEST_LINES    (200)                                                       // Before the 6845 is set up, its frames are very short.
#define SYNC_TO_PICTURE (30)                                                        // From horizontal sync, at 2MHz, in the MOS's modes
#define MARGIN          (64)                                                        // Pixels to the left of that picture
#define ACCESS          (3)                                                         // Cycles from the start of an instruction to when it uses a chip, usually

enum { LATCH_SOUND,LATCH_CLOCK_READ,LATCH_CLOCK_DATA,LATCH_KEYBOARD,LATCH_SIZE_0,LATCH_SIZE_1,LATCH_CAPS,LATCH_SHIFT };
#define IS_SET(n)       ((bbc.latch >> (n)) & 1)
#define CLOCK_SELECT    (0x40)                                                      // The system VIA's port B
#define CLOCK_ADDRESS   (0x80)
#define SETTINGS        (14)
#define NO_BUTTONS      (0x30)

BBC bbc;
int bbcSlow = 0;
static ROMFILE roms[BBC_ROMS];
static int64_t now = 0,sliceEnd = 0,lineStart = 0;
static bool running = false,drawing = false;
static int drawn = 0;                                                               // Characters of this line
static uint8_t portB = 0;

static const uint8_t settings[] = { 0,0,0,0,0,0xC9,0xFF,0xFF,0x12,0x00,0x17,0x0A,0x1E,0x05,0x00,0x35,0xA6 }; // As a Master's MOS 3.20 has them

int64_t BBCClock(void) { return now; }

// *******************************************************************************************
//
//                                          The picture
//
// *******************************************************************************************

/**
 * @brief      Where a character is. Teletext's are 1K. The others wrap round at $8000, to the start of a screen of the size the MOS has said.
 */
static inline uint16_t _Address(uint16_t ma,int line) {
    static const uint16_t sizes[4] = { 0x4000,0x5000,0x2000,0x2800 };
    if (ma & 0x2000) return 0x3C00 | ((ma & 0x800) << 3) | (ma & 0x3FF);
    uint16_t a = (ma << 3) | (line & 7);
    if (ma & 0x1000) a -= sizes[(IS_SET(LATCH_SIZE_0) << 1) | IS_SET(LATCH_SIZE_1)];
    return a & 0x7FFF;
}

/**
 * @brief      Draw this line up to a time.
 */
static void KEEPINRAM(_DrawTo)(int64_t time) {
    const CRTC *c = &bbc.crtc;
    const int width = ULAIsFast(&bbc.ula) ? 1 : 2;
    int to = (int)(time - lineStart) / width;
    if (to > c->shown) to = c->shown;
    if (!drawing || drawn >= to) return;
    const uint8_t *screen = bbcMemory.ram + ((bbcMemory.acccon & 1) ? BBC_SHADOW : 0);
    const int left = MARGIN + ((c->chars - c->r[2]) * width - SYNC_TO_PICTURE) * ULA_BYTE + (bbc.ula.isTeletext ? 2 * ULA_BYTE * 2 : 0);
    const uint16_t cursor = (c->r[14] << 8) | c->r[15];
    const bool hasCursor = CRTCHasCursor(c),isBlank = !bbc.ula.isTeletext && (c->line & 8);
    for (;drawn < to;drawn++) {
        const uint16_t ma = (c->address + drawn) & 0x3FFF;
        ULAByte(&bbc.ula,left + drawn * width * ULA_BYTE,screen[_Address(ma,c->line)],c->line,isBlank,hasCursor && ma == cursor);
    }
}

// *******************************************************************************************
//
//                                      The slow data bus
//
// *******************************************************************************************

/**
 * @brief      What is on the system VIA's port A : the keyboard, or the clock.
 */
static void _DataBus(int64_t t) {
    const uint8_t out = VIAGetPortOutputs(&bbc.system,VIA_PORT_A,t);
    uint8_t in = 0xFF;
    if (!IS_SET(LATCH_KEYBOARD)) in = (out & 0x7F) | (KEYIsDown(out & 0x7F) ? 0x80 : 0);
    if ((portB & CLOCK_SELECT) && IS_SET(LATCH_CLOCK_READ) && IS_SET(LATCH_CLOCK_DATA)) in = bbc.clock[bbc.clockAt];
    VIASetPortInputs(&bbc.system,VIA_PORT_A,in,t);
    VIASetControlLine(&bbc.system,VIA_CA2,IS_SET(LATCH_KEYBOARD) ? KEYAnyDown(-1) : KEYAnyDown(out & 15),t);
}

/**
 * @brief      The system VIA has been written to.
 */
static void _SystemOutputs(int64_t t) {
    const uint8_t b = VIAGetPortOutputs(&bbc.system,VIA_PORT_B,t),was = bbc.latch;
    const uint8_t bit = 1 << (b & 7);
    bbc.latch = (b & 8) ? bbc.latch | bit : bbc.latch & ~bit;
    const uint8_t a = VIAGetPortOutputs(&bbc.system,VIA_PORT_A,t);
    if (((was >> LATCH_SOUND) & 1) && !IS_SET(LATCH_SOUND)) PSGWrite(a,t * 4);      // (t is in microseconds.)
    if (b & CLOCK_SELECT) {
        if ((portB & CLOCK_ADDRESS) && !(b & CLOCK_ADDRESS)) bbc.clockAt = a & 63;
        const bool ends = ((was >> LATCH_CLOCK_DATA) & 1) && !IS_SET(LATCH_CLOCK_DATA);
        if (ends && !IS_SET(LATCH_CLOCK_READ) && bbc.clockAt != 12 && bbc.clockAt != 13) bbc.clock[bbc.clockAt] = a;
    }
    portB = b;
    _DataBus(t);
}

// *******************************************************************************************
//
//                                          The chips
//
// *******************************************************************************************

static bool _IsSlow(uint16_t a) { return a < 0xFE20 || (a >= 0xFE40 && a < 0xFE80); }

/**
 * @return     When this access is. A slow chip has to wait for its own clock.
 */
static int64_t _Time(uint16_t a,int left) {
    int64_t t = running ? sliceEnd - left + ACCESS : now;
    bbcSlow = 0;
    if (_IsSlow(a)) { bbcSlow = 1 + (t & 1);t += bbcSlow; }
    return t;
}

static void _CheckInterrupt(int64_t t) {
    C02SetIRQ(VIAInterrupt(&bbc.system,t >> 1) || VIAInterrupt(&bbc.user,t >> 1));
}

/**
 * @brief      The disk controller wants a byte moved, or has finished. An NMI is when that starts to be so.
 */
static void _CheckNMI(void) {
    static bool was = false;
    const bool is = bbc.fdc.request || bbc.fdc.interrupt;
    if (is && !was) C02NMI();
    was = is;
}

uint8_t KEEPINRAM(BBCReadChip)(uint16_t a,int left) {
    const int64_t t = _Time(a,left);
    uint8_t d = 0xFF;
    if (a < 0xFE00) return d;                                                       // FRED and JIM : nothing is there
    if (a < 0xFE08) return CRTCRead(&bbc.crtc,a & 1);
    if (a < 0xFE10) return (a & 1) ? 0 : 0x02;                                      // The serial chip : it can always send
    if (a >= 0xFE18 && a < 0xFE1C) return ((a & 3) == 0) ? 0x40 : 0x80;             // The converter : done, and in the middle
    if (a >= 0xFE24 && a < 0xFE30) { d = DSKRead(a,t);_CheckNMI();return d; }
    if (a >= 0xFE30 && a < 0xFE34) return bbcMemory.romsel;
    if (a >= 0xFE34 && a < 0xFE38) return bbcMemory.acccon;
    if (a >= 0xFE40 && a < 0xFE80) {
        VIA *v = (a < 0xFE60) ? &bbc.system : &bbc.user;
        if (v == &bbc.system) _DataBus(t >> 1);
        d = VIARead(v,a & 15,t >> 1);
        _CheckInterrupt(t);
    }
    return d;
}

void KEEPINRAM(BBCWriteChip)(uint16_t a,uint8_t d,int left) {
    const int64_t t = _Time(a,left);
    if (a < 0xFE00) return;
    if (a < 0xFE08) { _DrawTo(t);CRTCWrite(&bbc.crtc,a & 1,d);return; }
    if (a >= 0xFE20 && a < 0xFE24) { _DrawTo(t);ULAWrite(&bbc.ula,a & 1,d);return; }
    if (a >= 0xFE24 && a < 0xFE30) { DSKWrite(a,d,t);_CheckNMI();C02StopExecution();return; }
    if (a >= 0xFE30 && a < 0xFE34) { MEMSetROMSEL(d);return; }
    if (a >= 0xFE34 && a < 0xFE38) { _DrawTo(t);MEMSetACCCON(d);return; }
    if (a >= 0xFE40 && a < 0xFE80) {
        VIA *v = (a < 0xFE60) ? &bbc.system : &bbc.user;
        VIAWrite(v,a & 15,d,t >> 1);
        if (v == &bbc.system) _SystemOutputs(t >> 1);
        _CheckInterrupt(t);
        C02StopExecution();                                                         // When it next interrupts may have changed.
    }
}

// *******************************************************************************************
//
//                                          Running
//
// *******************************************************************************************

static void KEEPINRAM(_RunTo)(int64_t end) {
    while (now < end) {
        FDCRun(&bbc.fdc,now / 2);_CheckNMI();
        _CheckInterrupt(now);
        int64_t next = end;
        if (FDCNext(&bbc.fdc) * 2 < next) next = FDCNext(&bbc.fdc) * 2;
        if (next <= now) next = now + 1;
        const uint64_t a = VIACyclesToInterrupt(&bbc.system,now >> 1),b = VIACyclesToInterrupt(&bbc.user,now >> 1);
        const int64_t first = ((now >> 1) + (int64_t)((a < b) ? a : b)) * 2;
        if (first < next) next = (first <= now) ? now + 1 : first;
        sliceEnd = next;running = true;
        const int done = C02Execute((int)(next - now));
        running = false;
        now += (done > 0) ? done : 1;
        BBCGetStatistics()->cycles += done;
    }
}

/**
 * @brief      Run a frame.
 *
 * @param[in]  draw  Show it
 */
void KEEPINRAM(BBCRunFrame)(bool draw) {
    static BBCLINE l;
    KEYUpdate();_DataBus(now >> 1);DSKUpdate();
    CRTC *c = &bbc.crtc;
    for (int line = 0;line < MOST_LINES;line++) {
        CRTCNextLine(c);
        if (c->isNewSync && line > FEWEST_LINES) line = MOST_LINES;                            // This line is the first of the next, but has to be run now.
        if (c->isNewSync) VIASetControlLine(&bbc.system,VIA_CA1,true,now >> 1);
        if (c->sync == 0) VIASetControlLine(&bbc.system,VIA_CA1,false,now >> 1);
        const int y = ((line >= MOST_LINES) ? 0 : line + 1) - FIRST_LINE;
        drawing = draw && y >= 0 && y < BBC_LINES;
        drawn = 0;
        ULAStartLine(&bbc.ula,c->line,c->scan == 0 && !c->isAdjusting,c->row == 0 && c->scan == 0);
        const int64_t end = lineStart + c->chars * (ULAIsFast(&bbc.ula) ? 1 : 2);
        _RunTo(end);
        if (drawing) {
            _DrawTo(end);
            l.line = y;l.isTeletext = bbc.ula.isTeletext;
            memcpy(l.pixels,bbc.ula.pixels,l.isTeletext ? ULA_TTX_PIXELS : ULA_PIXELS);
            VIDLine(&l);
        }
        lineStart = end;
    }
    PSGRun(now * 2);
}

static void _Start(void) {
    bbc.latch = 0xFF;portB = 0;
    VIAReset(&bbc.user,now >> 1);
    DSKReset();
    MEMSetROMSEL(0);MEMSetACCCON(0);
    C02Reset();
}

/**
 * @brief      BREAK doesn't reset the system VIA, which is how the MOS knows.
 */
void BBCPressBreak(void) { _Start(); }

static bool hasSettings = false;

void BBCSetSettings(const uint8_t *from,int count) {
    memset(bbc.clock + SETTINGS,0,BBC_SETTINGS);
    memcpy(bbc.clock + SETTINGS,from,(count > BBC_SETTINGS) ? BBC_SETTINGS : count);
    hasSettings = true;
}

const uint8_t *BBCGetSettings(void) { return bbc.clock + SETTINGS; }

void BBCReset(void) {
    MEMReset(roms[ROM_MASTER].data);
    CRTCReset(&bbc.crtc);
    ULASetFont(&bbc.ula,roms[ROM_FONT].data);ULAReset(&bbc.ula);
    VIAReset(&bbc.system,now >> 1);
    VIASetPortInputs(&bbc.system,VIA_PORT_B,0xCF | NO_BUTTONS,now >> 1);
    if (!hasSettings) BBCSetSettings(settings,sizeof(settings));                    // They are kept when it is turned off.
    PSGReset();
    bbc.clock[13] = 0x80;                                                           // Its battery is good.
    _Start();
    VIDRedraw();
}

void BBCSetROMs(const ROMFILE *files) { memcpy(roms,files,sizeof(roms)); }
bool BBCInitialise(void) { return MEMInitialise() && VIDInitialise(); }
