// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The BBC Micro emulator, on the board and on the PC.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      In the runtime, these options can be given (help.txt has them too) :
//
//          -model <name>       master, b or b+
//          -load <file>        A disk from the PC : .ssd, .dsd, .adf or .adl. It starts itself, if it can
//                              Or a tape, .uef
//          -a -b <path>        A disk on the storage, in drive 0 or 1
//          -tape <path>        A tape on the storage
//          -turbo              The CPU as fast as it will go
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save all 128K of RAM when it closes
//          -samples <file>     Save the sound : 16 bit samples, one channel
//          -type <text>        Type this once it is ready. \n is RETURN
//

#include "bbc.h"
#include "bbc_machine.h"
#include "psg_module.h"
#include "control_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define MOST_LOADED     (4 * 1024 * 1024)

static ROMFILE roms[BBC_ROMS + 1] = {                                               // In BBCROM's order. Which are needed depends on the model
    { "saa5050",960 },{ "mos320.ic24",0x20000,true },{ "os12.rom",0x4000,true },{ "basic2.rom",0x4000,true },{ "bpos2.ic71",0x8000,true },
    { "ddfs223.rom",0x4000,true },{ NULL }
};
static bool isModelAsked = false;                                                   // With -model

static bool _SavePicture(const char *name) {
    FILE *f = fopen(name,"wb");
    if (f == NULL) { LOG("Can't write %s",name);return false; }
    VIDRedraw();BBCRunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static FILE *samples = NULL;
static void _SaveSample(int16_t s) { if (samples != NULL) fwrite(&s,sizeof(s),1,samples); }

static void _Restart(int how) { if (how == 2) INPStartTape(); else if (how == 1) INPStartDisk(); else INPRestart(); }

static bool _Load(const char *file,bool *isTape) {
    FILE *f = fopen(file,"rb");
    uint8_t *data = (f == NULL) ? NULL : malloc(MOST_LOADED);
    const int size = (data == NULL) ? 0 : (int)fread(data,1,MOST_LOADED,f);
    if (f != NULL) fclose(f);
    const char *name = strrchr(file,'/');
    char where[FS_MAXFILENAMESIZE+1];
    snprintf(where,sizeof(where),"/%s",(name == NULL) ? file : name + 1);
    const char *type = strrchr(where,'.');
    *isTape = type != NULL && strcasecmp(type,".uef") == 0;
    const bool ok = size > 0 && (*isTape ? TAPInsertData(where,data,size) : DSKInsertData(0,where,data,size));
    free(data);
    return ok;
}

/**
 * @brief      Only the ROMs of the model that is chosen have to be there. If they aren't, use a model that has its own, unless this
 *             one was asked for. If there is none, wait for them.
 *
 * @return     false : they aren't coming.
 */
static bool _CheckROMs(void) {
    const char *missing = BBCMissingROMs(BBCGetModel());
    if (missing[0] == '\0') return true;
    for (int i = 0;i < MODELS && !isModelAsked;i++) {
        if (BBCMissingROMs(i)[0] != '\0') continue;
        LOG("There are no ROMs for the %s, so it is the %s",BBCModelName(BBCGetModel()),BBCModelName(i));
        BBCSetModel(i);
        return true;
    }
    missing = BBCMissingROMs(BBCGetModel());
    for (int i = 0;i < BBC_ROMS;i++) if (strstr(missing,roms[i].name) != NULL) roms[i].isOptional = false;
    CTLSetWaiting(true);
    if (!ROMLoad("bbc",roms,CTLUpdate)) return false;
    BBCSetROMs(roms);
    CTLSetWaiting(false);
    return true;
}

static void _SetModel(const char *name) {
    static const char *names[MODELS] = { "master","b","b+" };
    for (int i = 0;i < MODELS;i++) if (strcasecmp(name,names[i]) == 0) { BBCSetModel(i);isModelAsked = true;return; }
    LOG("There is no %s : it can be master, b or b+",name);
}

int MAINPROGRAM(void) {
    uint32_t wanted = 0;
    const char *picture = NULL,*dump = NULL,*text = NULL;
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!BBCInitialise()) { LOG("Not enough memory");return 1; }
    if (!ROMLoad("bbc",roms,CTLUpdate)) return 1;
    BBCSetROMs(roms);
    PSGSetSampleRate(SNDGetSampleFrequency());SNDSetSource(PSGRender);
    INPInitialise();
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);
    #endif
    SETSetVolume(SETGetVolume());CTLSetRestart(_Restart);
    SETLoad();
    bool startsDisk = false,startsTape = false;
    for (int i = 0;i < COMArgumentCount();i++) if (strcmp(COMArgument(i),"-turbo") == 0) BBCSetTurbo(true);
    for (int i = 0;i + 1 < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-model") == 0) _SetModel(value);
        if (strcmp(option,"-speed") == 0) BBCSetSpeed(atoi(value));
        if (strcmp(option,"-frames") == 0) wanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) picture = value;
        if (strcmp(option,"-dump") == 0) dump = value;
        if (strcmp(option,"-type") == 0) text = value;
        if ((strcmp(option,"-a") == 0 || strcmp(option,"-b") == 0) && !DSKInsert(option[1] - 'a',value)) LOG("%s can't be used as a disk",value);
        if (strcmp(option,"-load") == 0) { if (!_Load(value,&startsTape)) { LOG("%s can't be loaded",value);return 1; }startsDisk = !startsTape; }
        if (strcmp(option,"-tape") == 0 && !TAPInsert(value)) LOG("%s can't be used as a tape",value);
        if (strcmp(option,"-samples") == 0) { samples = fopen(value,"wb");PSGSetTap(_SaveSample); }
    }
    if (!_CheckROMs()) return 1;
    if (startsDisk) INPStartDisk(); else if (startsTape) INPStartTape(); else INPRestart();
    if (text != NULL) INPTypeWhenReady(text);
    const BBCSTATISTICS *s = BBCGetStatistics();
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        CTLUpdate();
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (BBCUpdate()) {
            INPFrame();
            if (wanted != 0 && s->frames >= wanted) goto done;
            if (BBCGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        COMUpdate();
    }
done:
    TAPFlush();
    DSKReset();                                                                     // (It saves what was written.)
    if (samples != NULL) fclose(samples);
    if (dump != NULL) { FILE *f = fopen(dump,"wb");if (f != NULL) { fwrite(bbcMemory.ram,1,BBC_RAM,f);fclose(f); } }
    return (picture == NULL || _SavePicture(picture)) ? 0 : 1;
}
