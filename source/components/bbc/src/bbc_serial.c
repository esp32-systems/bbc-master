// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbc_serial.c
//      Purpose :   The 6850, the serial ULA, and tapes : .uef
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .uef file is chunks : each is a number of 16 bits, a length of 32, and what is in it. Those of a tape are bytes, a tone, or
//      silence, so the bytes go straight to the 6850 and the waves aren't made. The file can be compressed, as gzip does it.
//
//      The tape only moves when the serial ULA has the motor on. PLAY is always pressed. RECORD is too, when the 6850's RTS lets it
//      send : that goes at the end of the tape.
//
//      The serial ULA tells the 6850 that there is a tone by a short pulse on its DCD, once it has lasted a while. The MOS uses that
//      to find where each block starts. RS423 has nothing on the end of it.
//
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "bbc_machine.h"
#include "bbc_inflate.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define MOST_TAPE       (4 * 1024 * 1024)
#define SPARE           (64 * 1024)                                                 // Room to record in
#define HEADER          (12)
#define CHUNK           (6)                                                         // Before what is in each
#define BLOCK_HEADER    (20)                                                        // From the end of its name to what is in it
#define SAVE_AFTER      (BBC_CLOCK)
#define NEVER           (INT64_MAX / 2)
#define TONE_SEEN       (BBC_CLOCK / 5)                                             // How long it lasts before the pulse,
#define PULSE           (BBC_CLOCK / 1000000 * 210)                                 // and how long that is
#define TONE_HZ         (2400)
#define GAP             (TONE_HZ)                                                   // A second, after what is recorded

#define STATUS_FULL     (0x01)                                                      // The 6850's status
#define STATUS_EMPTY    (0x02)
#define STATUS_NO_TONE  (0x04)
#define STATUS_OVERRUN  (0x20)
#define STATUS_IRQ      (0x80)
#define IS_RESET        ((control & 3) == 3)
#define CAN_SEND        (((control >> 5) & 3) != 2)                                 // RTS
#define IS_MOTOR_ON     (ula & 0x80)
#define IS_RS423        (ula & 0x40)

typedef enum { ITEM_NONE,ITEM_BYTE,ITEM_TONE,ITEM_SILENCE } KIND;

static uint8_t control = 3,ula = 0,status = 0,received = 0;
static bool isPulseSeen = false;                                                    // It is kept until the CPU has looked
static int64_t sendEnds = NEVER;                                                    // The byte that is being sent
static uint8_t waiting = 0;
static bool isSending = false,isWaiting = false;

static uint8_t *tape = NULL;                                                        // The file, not compressed
static int size = 0,space = 0;
static char where[FS_MAXFILENAMESIZE+1] = "";
static bool isChanged = false,isProtected = false,isFast = true;
static int64_t changedAt = 0;

static struct {
    int chunk,next,at,left;                                                         // Where they are in the file, and the bytes left in this one
    KIND kind;                                                                      // What is under the head,
    uint8_t value;
    int64_t ends;                                                                   // when it ends, or how much is left if the motor is off
    int64_t toneFrom;                                                               // NEVER : there isn't one
    int64_t pulse;                                                                  // When it next starts or ends
    bool isPulse;
    double hertz;                                                                   // Usually 1200 : a bit's
    int baud;
    int bits;                                                                       // In each byte, with its start and stop
} t;

static struct { bool isOn;int64_t from;int length; } record;                        // from : when what is being recorded now began

static void *_Allocate(int bytes) {
    #ifdef RUNTIME
    return malloc(bytes);
    #else
    return heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static inline int _Word(int p) { return (p + 2 <= size) ? tape[p] | (tape[p + 1] << 8) : 0; }
static inline int _Long(int p) { return (p + 4 <= size) ? (_Word(p) | (_Word(p + 2) << 16)) & 0x7FFFFFFF : 0; }

/**
 * @brief      A .uef's floating point : 23 bits, their sign, and an exponent.
 */
static double _Float(int p) {
    if (p + 4 > size) return 0;
    const int exponent = ((tape[p + 3] & 0x7F) << 1) | (tape[p + 2] >> 7);
    double v = (_Word(p) | ((tape[p + 2] & 0x7F) << 16) | 0x800000) / 8388608.0;
    for (int i = 127;i < exponent;i++) v *= 2;
    for (int i = exponent;i < 127;i++) v /= 2;
    return (tape[p + 3] & 0x80) ? -v : v;
}

// *******************************************************************************************
//
//                                       What is on the tape
//
// *******************************************************************************************

static void _Rewind(void) {
    memset(&t,0,sizeof(t));
    t.chunk = t.next = HEADER;t.toneFrom = t.pulse = NEVER;t.hertz = 1200;t.baud = 1200;t.bits = 10;
}

//
//      Fast tapes. The next byte comes soon after one is taken, not 8ms : the MOS takes it in its interrupt, and the program
//      has it from there a little later. Tones and silences are as short as the MOS can use.
//
#define FAST_BYTE       ((int64_t)BBC_CLOCK / 1000000 * 2500)                      // Most can use 1000, but Dare Devil Denis can't use 2000
#define FAST_SEEN       (BBC_CLOCK / 25)                                            // Instead of TONE_SEEN
#define FAST_GAP        (0.10)                                                      // Seconds

static void _Taken(int64_t now) {
    if (isFast && t.kind == ITEM_BYTE && t.ends > now + FAST_BYTE && IS_MOTOR_ON && !record.isOn) t.ends = now + FAST_BYTE;
}

static int64_t _Seconds(double s) { return (s <= 0) ? 1 : (s > 3600) ? (int64_t)3600 * BBC_CLOCK : (int64_t)(s * BBC_CLOCK); }

static void _Is(KIND kind,double seconds) {
    if (isFast && kind != ITEM_BYTE && seconds > FAST_GAP) seconds = FAST_GAP;
    t.kind = kind;t.ends += _Seconds(seconds);
}

/**
 * @brief      The next thing on the tape.
 */
static void _NextItem(void) {
    while (true) {
        if (t.left > 0) {                                                           // More of this chunk's bytes
            t.left--;t.value = tape[t.at++];
            _Is(ITEM_BYTE,t.bits / (t.hertz * t.baud / 1200));
            return;
        }
        const int p = t.chunk = t.next,length = _Long(p + 2),d = p + CHUNK;
        if (tape == NULL || p + CHUNK > size || length < 0 || length > size - d) { t.kind = ITEM_NONE;t.next = size;return; }
        t.next = d + length;
        switch (_Word(p)) {
            case 0x100:                                                             // Bytes, with one start and one stop bit
                t.at = d;t.left = length;t.bits = 10;break;
            case 0x104:                                                             // Bytes, with others
                if (length < 3) break;
                t.at = d + 3;t.left = length - 3;
                t.bits = 1 + tape[d] + (tape[d + 1] != 'N') + ((int8_t)tape[d + 2] < 0 ? -(int8_t)tape[d + 2] : tape[d + 2]);
                break;
            case 0x110: _Is(ITEM_TONE,_Word(d) / (t.hertz * 2));return;
            case 0x111:                                                             // A tone with a byte in the middle, which some tapes start with
                _Is(ITEM_TONE,(_Word(d) + _Word(d + 2)) / (t.hertz * 2) + 10 / t.hertz);return;
            case 0x112: _Is(ITEM_SILENCE,_Word(d) / (t.hertz * 2));return;
            case 0x116: _Is(ITEM_SILENCE,_Float(d));return;
            case 0x113: { const double h = _Float(d);if (h > 100 && h < 10000) t.hertz = h;break; }
            case 0x117: t.baud = (_Word(d) == 300) ? 300 : 1200;break;
        }
    }
}

// *******************************************************************************************
//
//                                           Recording
//
// *******************************************************************************************

static bool _Room(int bytes) {
    if (size + bytes <= space) return true;
    if (size + bytes + SPARE > MOST_TAPE) return false;
    uint8_t *bigger = _Allocate(size + bytes + SPARE);
    if (bigger == NULL) return false;
    memcpy(bigger,tape,size);
    free(tape);
    tape = bigger;space = size + bytes + SPARE;
    return true;
}

static void _Put(int value,int bytes) { for (;bytes > 0;bytes--,value >>= 8) tape[size++] = value; }

static void _AddChunk(int kind,int value) { if (_Room(CHUNK + 2)) { _Put(kind,2);_Put(2,4);_Put(value,2); } }

/**
 * @brief      The tone up to now has to be recorded, as something else follows.
 */
static void _AddTone(int64_t now) {
    int64_t cycles = (now - record.from) * TONE_HZ / BBC_CLOCK;
    if (cycles < 4) return;                                                         // Only what is between two bytes
    record.length = 0;
    for (;cycles > 0;cycles -= 0xFFFF) _AddChunk(0x110,(cycles > 0xFFFF) ? 0xFFFF : (int)cycles);
}

static void _RecordByte(uint8_t d,int64_t from,int64_t ends) {
    if (!record.isOn) return;
    _AddTone(from);
    if (record.length == 0) { if (!_Room(CHUNK + 1)) return;_Put(0x100,2);_Put(0,4); } else if (!_Room(1)) return;
    _Put(d,1);record.length++;
    const int start = size - record.length - 4;
    for (int i = 0;i < 4;i++) tape[start + i] = record.length >> (i * 8);
    record.from = ends;
}

static void _CheckRecording(int64_t now) {
    const bool is = tape != NULL && !isProtected && IS_MOTOR_ON && !IS_RS423 && !IS_RESET && CAN_SEND;
    if (is == record.isOn) return;
    if (is) { record.isOn = true;record.from = now;record.length = 0;return; }
    const int before = size;
    _AddTone(now);_AddChunk(0x112,GAP);
    record.isOn = false;isChanged = true;changedAt = now;
    if (t.next >= before) { t.next = size;t.left = 0;t.kind = ITEM_NONE; }          // The tape is after it.
}

// *******************************************************************************************
//
//                                    The 6850 and serial ULA
//
// *******************************************************************************************

bool KEEPINRAM(SERInterrupt)(void) {
    if (IS_RESET) return false;
    return ((control & 0x80) && ((status & (STATUS_FULL | STATUS_OVERRUN)) || isPulseSeen)) || ((control & 0x60) == 0x20 && (status & STATUS_EMPTY));
}

/**
 * @return     How long it takes to send a byte. The ULA divides 13MHz, and the 6850 divides that by 1, 16 or 64.
 */
static int64_t _ByteTime(void) {
    static const uint16_t bauds[8] = { 19200,1200,4800,150,9600,300,2400,75 },divides[4] = { 1,16,64,64 };
    return (int64_t)BBC_CLOCK * 10 * divides[control & 3] / (bauds[ula & 7] * 64);
}

static void _Send(uint8_t d,int64_t now) {
    isSending = true;
    sendEnds = now + _ByteTime();
    _RecordByte(d,now,sendEnds);
}

static void _Received(uint8_t d) {
    if (IS_RESET || IS_RS423) return;
    if (status & STATUS_FULL) status |= STATUS_OVERRUN; else { received = d;status |= STATUS_FULL; }
}

static void _StartTone(int64_t now) { if (t.toneFrom == NEVER) { t.toneFrom = now;t.pulse = now + (isFast ? FAST_SEEN : TONE_SEEN);t.isPulse = false; } }

static void _EndItem(void) {
    const int64_t at = t.ends;
    if (t.kind == ITEM_BYTE) _Received(t.value);
    _NextItem();
    if (t.kind == ITEM_TONE) _StartTone(at); else { t.toneFrom = t.pulse = NEVER;t.isPulse = false; }
}

/**
 * @brief      Do whatever has happened by now.
 */
void KEEPINRAM(SERRun)(int64_t now) {
    if (sendEnds <= now) {
        const int64_t at = sendEnds;
        isSending = false;sendEnds = NEVER;
        if (isWaiting) { isWaiting = false;status |= STATUS_EMPTY;_Send(waiting,at); }
    }
    if (!IS_MOTOR_ON || tape == NULL || record.isOn) return;
    while (true) {
        if (t.pulse <= now && t.pulse <= t.ends) {
            t.isPulse = !t.isPulse;
            t.pulse = t.isPulse ? t.pulse + PULSE : NEVER;
            if (t.isPulse && !IS_RS423 && !IS_RESET) isPulseSeen = true;
        } else if (t.kind != ITEM_NONE && t.ends <= now) _EndItem();
        else return;
    }
}

/**
 * @return     When something next happens.
 */
int64_t KEEPINRAM(SERNext)(void) {
    int64_t next = sendEnds;
    if (IS_MOTOR_ON && tape != NULL && !record.isOn) {
        if (t.kind != ITEM_NONE && t.ends < next) next = t.ends;
        if (t.pulse < next) next = t.pulse;
    }
    return next;
}

static void _SetMotor(bool on,int64_t now) {                                        // Its times are kept from where it stops.
    if (on == (IS_MOTOR_ON != 0)) return;
    const int64_t by = on ? now : -now;
    t.ends += by;
    if (t.toneFrom != NEVER) t.toneFrom += by;
    if (t.pulse != NEVER) t.pulse += by;
    if (on && t.kind == ITEM_NONE && t.next < size) { t.ends = now;_NextItem();if (t.kind == ITEM_TONE) _StartTone(now); }
}

uint8_t SERRead(int reg,int64_t now) {
    SERRun(now);
    if (reg & 1) {
        if (status & STATUS_FULL) _Taken(now);
        status &= ~(STATUS_FULL | STATUS_OVERRUN);isPulseSeen = false;
        return received;
    }
    return IS_RESET ? 0 : status | ((isPulseSeen || (t.isPulse && IS_MOTOR_ON)) ? STATUS_NO_TONE : 0) | (SERInterrupt() ? STATUS_IRQ : 0);
}

void SERWrite(int reg,uint8_t d,int64_t now) {
    SERRun(now);
    if (reg >= 8) { _SetMotor((d & 0x80) != 0,now);ula = d; }
    else if (reg & 1) {
        if (IS_RESET) return;
        waiting = d;isWaiting = true;status &= ~STATUS_EMPTY;
        if (!isSending) { isSending = true;sendEnds = now + _ByteTime() / 10; }     // It starts at the next bit. The MOS sends one twice if not
    } else {
        control = d;
        if (IS_RESET) { status = STATUS_EMPTY;isPulseSeen = isSending = isWaiting = false;sendEnds = NEVER; }
    }
    _CheckRecording(now);
}

void SERReset(int64_t now) { SERWrite(8,0,now);SERWrite(0,3,now); }

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

const char *TAPWhere(void) { return where; }
int TAPPercent(void) { return (tape == NULL || size <= HEADER) ? 0 : (int)((int64_t)((t.left > 0) ? t.at : t.next) * 100 / size); }
bool TAPIsTurning(void) { return IS_MOTOR_ON && tape != NULL && (record.isOn || t.kind != ITEM_NONE); }
bool TAPIsFast(void) { return isFast; }
void TAPSetFast(bool on) { isFast = on; }

static void _Save(void) {
    if (!isChanged) return;
    isChanged = false;
    int32_t h = STGIsAvailable() ? FSOpenMode(where,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0 && FSWrite(h,tape,size) == size;
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    if (!ok) { LOG("Can't write to %s",where);isProtected = true; }
}

void TAPUpdate(void) { if (isChanged && !record.isOn && BBCClock() - changedAt > SAVE_AFTER) _Save(); }
void TAPFlush(void) { SERReset(BBCClock());_Save(); }

void TAPRewind(void) {
    const bool wasOn = IS_MOTOR_ON;
    if (wasOn) { _SetMotor(false,BBCClock());ula &= 0x7F; }
    _CheckRecording(BBCClock());
    _Rewind();
    if (wasOn) { _SetMotor(true,BBCClock());ula |= 0x80; }
}

/**
 * @return     What to type to start it. The first file is BASIC if it starts with a line.
 */
const char *TAPCommand(void) {
    for (int p = HEADER;tape != NULL && p + CHUNK <= size;) {
        const int length = _Long(p + 2),d = p + CHUNK;
        if (length < 0 || length > size - d) break;
        p = d + length;
        if (_Word(d - CHUNK) != 0x100 || length < 20) continue;
        int at = d;
        while (at < d + 4 && tape[at] != '*') at++;                                 // It may have a byte or two before it.
        if (tape[at] != '*') continue;
        const int name = at + 1;
        for (at = name;at < d + length && at < name + 11 && tape[at] != 0;at++) { }
        at += BLOCK_HEADER;                                                         // Its addresses, number, length, flag and checksum
        if (at + 2 > d + length) continue;
        return (tape[at] == 13 && tape[at + 1] < 0x80) ? "*TAPE\nCHAIN \"\"\n" : "*TAPE\n*RUN\n";
    }
    return "*TAPE\nCHAIN \"\"\n";
}

bool TAPInsertData(const char *name,const uint8_t *data,int bytes) {
    uint8_t *new = NULL;
    if (name[0] != '\0') {
        uint32_t whole = 0;
        const bool isPacked = bytes > 18 && data[0] == 0x1F && data[1] == 0x8B;
        if (isPacked) new = ARCUnzip(data,bytes,&whole);
        else if (bytes > 0 && bytes <= MOST_TAPE) { new = _Allocate(bytes);whole = bytes;if (new != NULL) memcpy(new,data,bytes); }
        if (new == NULL || whole < HEADER || whole > MOST_TAPE || memcmp(new,"UEF File!",10) != 0) { free(new);return false; }
        bytes = whole;
    }
    TAPRewind();_Save();
    free(tape);
    tape = new;size = space = (new == NULL) ? 0 : bytes;isProtected = false;
    snprintf(where,sizeof(where),"%s",name);
    TAPRewind();
    return true;
}

bool TAPInsert(const char *name) {
    if (name[0] == '\0') return TAPInsertData("",NULL,0);
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t bytes = FSSize(h);
    uint8_t *data = (bytes > 0 && bytes <= MOST_TAPE) ? _Allocate(bytes) : NULL;
    const bool ok = data != NULL && FSRead(h,data,bytes) == bytes;
    FSClose(h);
    const bool isIn = ok && TAPInsertData(name,data,bytes);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) isProtected = true;
    return isIn;
}

bool TAPCreate(const char *name) {
    static const uint8_t start[HEADER] = { 'U','E','F',' ','F','i','l','e','!',0,10,0 };
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    if (h < 0) return false;
    const bool ok = FSWrite(h,(uint8_t *)start,HEADER) == HEADER;
    return FSClose(h) >= 0 && ok;
}
