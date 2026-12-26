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
//      It is run a line at a time, in cycles of 2MHz. In a line, the CPU is run up to the next time a VIA could interrupt.
//      The picture is drawn as far as it has got whenever the video ULA or 6845 is written to, and at the end of the line.
//
//      A frame is from one vertical sync to the next, wherever the 6845 has put it.
//

#include <string.h>
#include <stdio.h>
#include <time.h>
#include "common_module.h"
#include "bbc_machine.h"
#include "psg_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define FIRST_LINE      (24)                                                        // Shown, after vertical sync
#define MOST_LINES      (400)                                                       // If there is no sync
#define FEWEST_LINES    (200)                                                       // Before the 6845 is set up, its frames are very short.
#define SYNC_TO_PICTURE (30)                                                        // From horizontal sync, at 2MHz, in the MOS's modes
#define MARGIN          (64)                                                        // Pixels to the left of that picture
#define TURBO_MOST      (32)
#define ACCESS          (3)                                                         // Cycles from the start of an instruction to when it uses a chip, usually

enum { LATCH_SOUND,LATCH_CLOCK_READ,LATCH_CLOCK_DATA,LATCH_KEYBOARD,LATCH_SIZE_0,LATCH_SIZE_1,LATCH_CAPS,LATCH_SHIFT };
#define IS_SET(n)       ((bbc.latch >> (n)) & 1)
#define CLOCK_SELECT    (0x40)                                                      // The system VIA's port B
#define CLOCK_ADDRESS   (0x80)
#define SETTINGS        (14)
#define BANK            (0x4000)
#define IS_MASTER       (bbc.model == MODEL_MASTER)

BBC bbc;
int bbcSlow = 0;
static ROMFILE roms[BBC_ROMS];
static int64_t now = 0,sliceEnd = 0,lineStart = 0;
static bool running = false,drawing = false;
static int drawn = 0;                                                               // Characters of this line
static uint8_t portB = 0;
static bool isTurbo = false,hasDFS = true;
static int turboRate = 1,rate = 1;                                                  // The CPU's cycles in each of the machine's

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
    const uint8_t *screen = bbcMemory.ram + (bbcMemory.isShadowShown ? BBC_SHADOW : 0);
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
    if (IS_MASTER && (portB & CLOCK_SELECT) && IS_SET(LATCH_CLOCK_READ) && IS_SET(LATCH_CLOCK_DATA)) in = bbc.clock[bbc.clockAt];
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
    if (IS_MASTER && (b & CLOCK_SELECT)) {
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

static bool _IsSlow(uint16_t a) { return a < 0xFE20 || (a >= 0xFE40 && a < 0xFE80) || (!IS_MASTER && a >= 0xFEC0 && a < 0xFEE0); }

/**
 * @return     When this access is. A slow chip has to wait for its own clock.
 */
static int64_t _Time(uint16_t a,int left) {
    int64_t t = running ? sliceEnd - left / rate + ACCESS : now;
    bbcSlow = 0;
    if (_IsSlow(a)) { bbcSlow = 1 + (t & 1);t += bbcSlow; }
    return t;
}

static bool isAsserted = false;

/**
 * @brief      While an interrupt is on, the CPU is run without looking for the next. So when it goes off, look again.
 */
static void KEEPINRAM(_CheckInterrupt)(int64_t t) {
    const bool is = VIAInterrupt(&bbc.system,t >> 1) || VIAInterrupt(&bbc.user,t >> 1) || SERInterrupt();
    if (isAsserted && !is) CPUStop();
    isAsserted = is;
    CPUSetIRQ(is);
}

/**
 * @brief      The disk controller wants a byte moved, or has finished. An NMI is when that starts to be so.
 */
static void _CheckNMI(void) {
    static bool was = false;
    const bool is = bbc.fdc.request || bbc.fdc.interrupt;
    if (is && !was) CPUNMI();
    was = is;
}

//
//      The B's and B+'s disk controller and converter are elsewhere. The drive's register has the same things in other bits.
//
#define IS_DISK(a)      (IS_MASTER ? (a) >= 0xFE24 && (a) < 0xFE30 : (a) >= 0xFE80 && (a) < 0xFE88)
#define IS_ADC(a)       (IS_MASTER ? (a) >= 0xFE18 && (a) < 0xFE1C : (a) >= 0xFEC0 && (a) < 0xFEE0)
#define IS_ROMSEL(a)    ((a) >= 0xFE30 && (a) < 0xFE34)
#define IS_ACCCON(a)    (bbc.model != MODEL_B && (a) >= 0xFE34 && (a) < 0xFE38)

static uint16_t _DiskAddress(uint16_t a) { return IS_MASTER ? a : (a & 4) ? 0xFE28 | (a & 3) : 0xFE24; }

static uint8_t _DiskControl(uint8_t d) {
    return IS_MASTER ? d : (d & 3) | ((d & 0x20) ? 0x04 : 0) | ((d & 0x04) ? 0x10 : 0) | ((d & 0x08) ? 0x20 : 0);
}

// *******************************************************************************************
//
//                                        The joysticks
//
// *******************************************************************************************

#define ADC_CYCLES      (20000)                                                     // 10ms, for the 12 bits. The quicker one takes 4.
#define ADC_QUICK       (8000)
#define ADC_IDLE        (INT64_MAX / 2)

static struct { int8_t x,y;bool isPressed;uint8_t held; } sticks[2];

void BBCSetStick(int n,int x,int y,bool isPressed) { sticks[n].x = x;sticks[n].y = y;sticks[n].isPressed = isPressed; }
void BBCHoldStick(int n,int bits) { sticks[n].held = bits; }

static void _Buttons(int64_t t) {
    const bool a = sticks[0].isPressed || (sticks[0].held & 16),b = sticks[1].isPressed || (sticks[1].held & 16);
    VIASetPortInputs(&bbc.system,VIA_PORT_B,0xCF | (a ? 0 : 0x10) | (b ? 0 : 0x20),t);
}

/**
 * @return     A channel, of 16 bits : left and up are the most.
 */
static uint16_t _Channel(int n) {
    const int stick = n >> 1,held = sticks[stick].held;
    const int v = (n & 1) ? sticks[stick].y + ((held & 2) ? 1 : 0) - ((held & 1) ? 1 : 0) : sticks[stick].x + ((held & 8) ? 1 : 0) - ((held & 4) ? 1 : 0);
    return (v < 0) ? 0xFFF0 : (v > 0) ? 0 : 0x7FF0;
}

static void _RunADC(int64_t t) {
    if (t < bbc.adc.done) return;
    bbc.adc.done = ADC_IDLE;
    bbc.adc.value = _Channel(bbc.adc.control & 3);
    VIASetControlLine(&bbc.system,VIA_CB1,false,t >> 1);
}

static uint8_t _ReadADC(int reg,int64_t t) {
    _RunADC(t);
    if (reg == 1) { VIASetControlLine(&bbc.system,VIA_CB1,true,t >> 1);return bbc.adc.value >> 8; }
    if (reg == 2) return bbc.adc.value & 0xF0;
    const bool isBusy = bbc.adc.done != ADC_IDLE;
    return (bbc.adc.control & 15) | ((bbc.adc.value >> 14) << 4) | (isBusy ? 0x80 : 0x40);
}

static void _WriteADC(int reg,uint8_t d,int64_t t) {
    if (reg != 0) return;
    bbc.adc.control = d;bbc.adc.done = t + ((d & 8) ? ADC_CYCLES : ADC_QUICK);
    VIASetControlLine(&bbc.system,VIA_CB1,true,t >> 1);
}

#define WHEN_CHANGES    (0x6FF0)                                                    // A VIA's registers that do : timers, shifter, ACR, IFR, IER

uint8_t KEEPINRAM(BBCReadChip)(uint16_t a,int left) {
    const int64_t t = _Time(a,left);
    uint8_t d = 0xFE;                                                               // Nothing : the bus still has the address's high byte. No second processor, for one
    if (a < 0xFE00) return 0xFF;                                                    // FRED and JIM : nothing is there
    if (a < 0xFE08) return CRTCRead(&bbc.crtc,a & 1);
    if (a < 0xFE10) { d = SERRead(a & 1,t);_CheckInterrupt(t);return d; }
    if (IS_ADC(a)) { d = _ReadADC(a & 3,t);_CheckInterrupt(t);return d; }
    if (!IS_MASTER && a >= 0xFE80 && a < 0xFE84) return d;                          // This can't be read. The DFS looks.
    if (IS_DISK(a)) { d = DSKRead(_DiskAddress(a),t);_CheckNMI();return d; }
    if (IS_ROMSEL(a)) return bbcMemory.romsel;
    if (IS_ACCCON(a)) return bbcMemory.acccon;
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
    if (a < 0xFE18) { SERWrite((a < 0xFE10) ? a & 1 : 8,d,t);_CheckInterrupt(t);CPUStop();return; }
    if (a >= 0xFE20 && a < 0xFE24) { _DrawTo(t);ULAWrite(&bbc.ula,a & 1,d);return; }
    if (IS_ADC(a)) { _WriteADC(a & 3,d,t);CPUStop();return; }
    if (IS_DISK(a)) { const uint16_t to = _DiskAddress(a);DSKWrite(to,(to == 0xFE24) ? _DiskControl(d) : d,t);_CheckNMI();CPUStop();return; }
    if (IS_ROMSEL(a)) { MEMSetROMSEL(d);return; }
    if (IS_ACCCON(a)) { _DrawTo(t);MEMSetACCCON(d);return; }
    if (a >= 0xFE40 && a < 0xFE80) {
        VIA *v = (a < 0xFE60) ? &bbc.system : &bbc.user;
        VIAWrite(v,a & 15,d,t >> 1);
        if (v == &bbc.system) _SystemOutputs(t >> 1);
        _CheckInterrupt(t);
        if ((WHEN_CHANGES >> (a & 15)) & 1) CPUStop();                              // When it next interrupts may have changed.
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
        _RunADC(now);SERRun(now);
        _CheckInterrupt(now);
        int64_t next = end;
        if (FDCNext(&bbc.fdc) * 2 < next) next = FDCNext(&bbc.fdc) * 2;
        if (bbc.adc.done < next) next = bbc.adc.done;
        if (SERNext() < next) next = SERNext();
        if (next <= now) next = now + 1;
        if (!isAsserted) {
            const uint64_t a = VIACyclesToInterrupt(&bbc.system,now >> 1),b = VIACyclesToInterrupt(&bbc.user,now >> 1);
            const int64_t first = ((now >> 1) + (int64_t)((a < b) ? a : b)) * 2;
            if (first < next) next = (first <= now) ? now + 1 : first;
        }
        sliceEnd = next;running = true;
        const int done = CPUExecute((int)(next - now) * rate);
        running = false;
        static int over = 0;                                                        // Less than a cycle of the machine's, with turbo
        over += done;
        now += (over >= rate) ? over / rate : 1;
        over = (over >= rate) ? over % rate : 0;
        BBCGetStatistics()->cycles += done;
    }
}

/**
 * @brief      The Master's clock. It keeps the PC's time, or on the board the network's, when it has it.
 */
static void _KeepTime(void) {
    static int wait = 0;
    if (!IS_MASTER || wait-- > 0) return;
    wait = 25;
    const time_t seconds = time(NULL);
    const struct tm t = *localtime(&seconds);
    const int values[10] = { t.tm_sec,-1,t.tm_min,-1,t.tm_hour,-1,t.tm_wday + 1,t.tm_mday,t.tm_mon + 1,t.tm_year % 100 };
    const bool isBinary = bbc.clock[11] & 4;
    for (int i = 0;i < 10;i++) if (values[i] >= 0) bbc.clock[i] = isBinary ? values[i] : (values[i] / 10 << 4) | (values[i] % 10);
}

/**
 * @brief      Run a frame.
 *
 * @param[in]  draw  Show it
 */
void KEEPINRAM(BBCRunFrame)(bool draw) {
    KEYUpdate();_DataBus(now >> 1);_Buttons(now >> 1);_KeepTime();DSKUpdate();TAPUpdate();
    rate = isTurbo ? turboRate : 1;
    CRTC *c = &bbc.crtc;
    for (int line = 0;line < MOST_LINES;line++) {
        CRTCNextLine(c);
        if (c->isNewSync && line > FEWEST_LINES) line = MOST_LINES;                            // This line is the first of the next, but has to be run now.
        if (c->isNewSync) VIASetControlLine(&bbc.system,VIA_CA1,true,now >> 1);
        if (c->sync == 0) VIASetControlLine(&bbc.system,VIA_CA1,false,now >> 1);
        const int y = ((line >= MOST_LINES) ? 0 : line + 1) - FIRST_LINE;
        drawing = draw && y >= 0 && y < BBC_LINES;
        drawn = 0;
        ULAStartLine(&bbc.ula,c->line,c->scan == 0 && !c->isAdjusting,c->row == 0 && c->scan == 0,drawing);
        const int64_t end = lineStart + c->chars * (ULAIsFast(&bbc.ula) ? 1 : 2);
        _RunTo(end);
        if (drawing) {
            _DrawTo(end);
            VIDLine(y,bbc.ula.isTeletext,bbc.ula.pixels);
        }
        lineStart = end;
    }
    PSGRun(now * 2);VIDFrame();
}

static void _Start(void) {
    bbc.latch = 0xFF;portB = 0;
    VIAReset(&bbc.user,now >> 1);
    DSKReset();
    MEMSetROMSEL(0);MEMSetACCCON(0);
    CPUReset();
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

// *******************************************************************************************
//
//                                         The models
//
// *******************************************************************************************

static int nextModel = MODEL_MASTER;

void BBCSetModel(int model) { nextModel = model; }
int BBCGetModel(void) { return nextModel; }

const char *BBCModelName(int model) {
    static const char *names[MODELS] = { "Master 128","Model B","Model B+" };
    return names[model];
}

const char *BBCMissingROMs(int model) {
    static const int8_t needs[MODELS][3] = { { ROM_MASTER,-1,-1 },{ ROM_B_MOS,ROM_B_BASIC,-1 },{ ROM_BPLUS,-1,-1 } };
    static char names[64];
    names[0] = '\0';
    for (int i = 0;i < 3;i++) {
        const int r = needs[model][i];
        if (r >= 0 && !ROMTryAgain("bbc",&roms[r])) snprintf(names + strlen(names),sizeof(names) - strlen(names),"%s%s",names[0] ? ", " : "",roms[r].name);
    }
    return names;
}

/**
 * @brief      Put the ROMs in : the MOS, and those in the 16 banks.
 */
static void _MapROMs(void) {
    const uint8_t *banks[16] = { NULL },*mos = NULL;
    switch (bbc.model) {
        case MODEL_MASTER:
            mos = roms[ROM_MASTER].data;
            for (int i = 9;i < 16;i++) banks[i] = mos + (i - 8) * BANK;
            break;
        case MODEL_B:
            mos = roms[ROM_B_MOS].data;
            banks[15] = roms[ROM_B_BASIC].data;banks[14] = hasDFS ? roms[ROM_DFS].data : NULL;
            break;
        case MODEL_BPLUS:
            mos = roms[ROM_BPLUS].data + BANK;
            banks[15] = roms[ROM_BPLUS].data;banks[14] = hasDFS ? roms[ROM_DFS].data : NULL;
            break;
    }
    MEMReset(bbc.model,mos,banks);
}

void BBCReset(void) {
    bbc.model = nextModel;
    _MapROMs();
    CRTCReset(&bbc.crtc);
    ULASetFont(&bbc.ula,roms[ROM_FONT].data);ULAReset(&bbc.ula);
    VIAReset(&bbc.system,now >> 1);
    VIASetPortInputs(&bbc.system,VIA_PORT_B,0xFF,now >> 1);
    if (!hasSettings) BBCSetSettings(settings,sizeof(settings));                    // They are kept when it is turned off.
    PSGReset();SERReset(now);
    bbc.adc.done = ADC_IDLE;
    bbc.clock[13] = 0x80;                                                           // Its battery is good.
    _Start();
    VIDRedraw();
}

void BBCSetROMs(const ROMFILE *files) { memcpy(roms,files,sizeof(roms)); }

/**
 * @brief      Leave out a B's or B+'s disk ROM, from the next reset. It uses memory that programs on tape want.
 */
void BBCSetDFS(bool on) { hasDFS = on; }

void BBCSetTurbo(bool on) { isTurbo = on;turboRate = 1; }
bool BBCGetTurbo(void) { return isTurbo; }

/**
 * @brief      After a frame : change turbo's speed for what is left of the time.
 *
 * @param[in]  taken  What it took, in microseconds
 * @param[in]  most   What it should
 */
void BBCAdjustTurbo(int taken,int most) {
    if (!isTurbo || taken <= 0) return;
    int better = turboRate * most / taken;
    if (better > turboRate + 1) better = turboRate + 1;                             // Slowly up, but straight down.
    turboRate = (better < 1) ? 1 : (better > TURBO_MOST) ? TURBO_MOST : better;
}

#ifdef CPU_DEBUGGER
static void _DebugInfo(int item,const char **name,char *value) {
    static const char *names[9] = { "ROM","ACC","LAT","LIN","","","CHR","","" };
    *name = names[item];
    const int values[4] = { bbcMemory.romsel,bbcMemory.acccon,bbc.latch,bbc.crtc.line };
    if (item < 4) sprintf(value,"%02X",values[item]);
    if (item == 6) sprintf(value,"%d",drawn);
}
static uint8_t _DebugPage(int page,uint16_t offset) { return bbcMemory.ram[(page * BANK + offset) & (BBC_RAM - 1)]; }
#endif

bool BBCInitialise(void) {
    #ifdef CPU_DEBUGGER
    DBGSetMachine(MEMPeek,_DebugInfo,BBCPressBreak);
    DBGSetPages(_DebugPage,BBC_RAM / BANK,0);
    #endif
    return MEMInitialise() && VIDInitialise();
}
