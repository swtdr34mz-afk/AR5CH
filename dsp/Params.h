/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
/* AR5CH's parameters: one monophonic voice of the Prophet-6 kind (two oscillators with a continuous shape, a triangle
 * sub, noise, a 24 dB low-pass and a 12 dB high-pass, two envelopes, an LFO, poly mod), the SLIDER that moves seven
 * things at once, two effects, glide, the arpeggiator and the 64-step sequencer.
 * Every value an integer: knobs 0..1000 (bipolar -500..500, the middle 0), switches their positions, so a host
 * automates them and a program keeps them. The sequence (64 steps: note, velocity, slew, four locks) lives in the
 * program beside the parameters (not automatable). */
#pragma once
#include <cstdint>
#include <string>

namespace ar5
{
constexpr int NCH = 1;               /* (one voice: the panel's lights and the processor's arrays keep their shape) */
constexpr int NSTEP = 64;
constexpr int8_t ST_REST = -1, ST_TIE = -2;
enum Lock { LK_CUT, LK_RES, LK_DECAY, LK_SLIDER, NLOCK };    /* what a step can set for itself */
constexpr int16_t LOCK_OFF = -1;                             /* (else 0..1000, the control's whole travel) */

enum KeyAmt { KA_OFF, KA_HALF, KA_FULL, NKEYAMT };
enum GlideMode { GM_FXRATE, GM_FXTIME, GM_FXRTA, GM_FXTMA, NGLIDEMODE };   /* (A: only legato) */
enum LfoShape { LS_TRI, LS_REVSAW, LS_SAW, LS_SQUARE, LS_RANDOM, NLFOSHAPE };
enum Fx1 { F1_OFF, F1_BBD, F1_DIST, F1_RING, NFX1 };
enum Fx2 { F2_OFF, F2_CHORUS, F2_PHASERH, F2_PHASERL, F2_PHASERM, NFX2 };
enum KeyMode { KM_LOW, KM_HIGH, KM_LAST, KM_LOWR, KM_HIGHR, KM_LASTR, NKEYMODE };   /* (R: every new note fires the envelopes) */
enum ArpMode { AM_UP, AM_DOWN, AM_UPDOWN, AM_RANDOM, AM_ASSIGN, NARPMODE };
enum TimeDiv { TD_2, TD_4, TD_8D, TD_8, TD_8S, TD_8T, TD_16, TD_16S, TD_16T, TD_32, NTIMEDIV };
enum SeqStart { SS_PLAY, SS_KEY, SS_HOST, NSEQSTART };
constexpr int NSCALE = 22;

enum Param {
    /* OSC 1, OSC 2 */
    P_O1FREQ, P_O1SHAPE, P_O1PW, P_SYNC,
    P_O2FREQ, P_O2FINE, P_O2SHAPE, P_O2PW, P_O2KEY, P_O2LOW, P_SLOP,
    /* MIXER */
    P_MIX1, P_MIX2, P_SUB, P_NOISE,
    /* the filters */
    P_CUT, P_RES, P_LPKEY, P_LPVEL, P_HCUT, P_HRES, P_HPKEY, P_HPVEL,
    /* the envelopes; EATT, EDEC: the panel's two knobs, both envelopes' times around what is programmed */
    P_LPAMT, P_HPAMT, P_FA, P_FD, P_FS, P_FR, P_AAMT, P_AVEL, P_AA, P_AD, P_AS, P_AR, P_EATT, P_EDEC,
    /* LFO */
    P_LFREQ, P_LSYNC, P_LSHAPE, P_LAMT, P_L_O1, P_L_O2, P_L_PW, P_L_LP, P_L_HP, P_L_VCA,
    /* MODULATION (poly mod) */
    P_PMFENV, P_PMOSC2, P_M_O1, P_M_SHAPE, P_M_PW, P_M_LP, P_M_HP,
    /* the SLIDER: where it is, LATCH, its seven amounts */
    P_SLIDER, P_LATCH, P_S_O1, P_S_O2, P_S_LP, P_S_HP, P_S_LFO, P_S_FX1, P_S_FX2,
    /* AFTERTOUCH */
    P_ATAMT, P_AT_O1, P_AT_O2, P_AT_LP, P_AT_HP, P_AT_VCA, P_AT_LFO,
    /* EFFECTS */
    P_FXON, P_FX1, P_FX1MIX, P_FX1P1, P_FX1P2, P_FX1SYNC, P_FX2, P_FX2MIX, P_FX2P1, P_FX2P2,
    /* playing */
    P_GLIDE, P_GLMODE, P_GLON, P_KEYMODE, P_BENDRANGE, P_SCALE,
    /* arpeggiator, sequencer, clock */
    P_ARP, P_ARPMODE, P_ARPOCT, P_HOLD, P_DIV, P_GATELEN, P_SEQLEN, P_SEQSTART, P_INTCLOCK, P_TEMPO,
    /* master */
    P_MTUNE, P_MVOL,
    NPARAM
};

enum Kind : uint8_t { K_KNOB, K_BIPOLAR, K_CHOICE, K_ONOFF, K_NUM };

struct ParamDef {
    const char *id;            /* the host's id (stable: saved projects) */
    const char *name;          /* the host's and the display's name */
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};

extern const ParamDef PARAMS[NPARAM];
extern const char *const LSHAPE_NAME[NLFOSHAPE];
extern const char *const FX1_NAME[NFX1];
extern const char *const FX2_NAME[NFX2];
extern const char *const ARPMODE_NAME[NARPMODE];
extern const char *const DIV_NAME[NTIMEDIV];
extern const char *const KEYMODE_NAME[NKEYMODE];
extern const char *const SCALE_NAME[NSCALE];
extern const char *const LOCK_NAME[NLOCK];
const char *fxParamName(int fx, int type, int k);      /* effect 1 or 2 (0, 1) of a type: its two controls' names ("" none) */
/* the pads: semitones above the pads' C for each of the eight front pads in a scale (0: normal, a keyboard) */
int scaleNote(int scale, int frontPad);

float envSeconds(int which, float v01);                /* 0 attack, 1 decay, 2 release: the seconds a knob stands for */
float lfoHz(float v01);
float lfoSyncDiv(int v, const char **name);            /* the LFO's rate as cycles a quarter note, LFO SYNC on */
float bbdSyncQuarters(int v, const char **name);       /* the delay's time in quarter notes, FX1 SYNC on */

struct Program;
/* the value as the display shows it; p1 (may be null): the program's other values (a synced rate, an effect's unit) */
void paramText(int p, int v, char *out, int n, const int16_t *all = nullptr);
std::string tipName(int p);

constexpr int NAME_LEN = 20, LEN_OVER = 110;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
    int8_t step[NSTEP];        /* a note 0..127, ST_REST or ST_TIE */
    int8_t vel[NSTEP];         /* each step's velocity, 1..127 */
    int8_t slew[NSTEP];        /* 1: the pitch slides into this step, the note before runs on */
    int8_t len[NSTEP];         /* how long it sounds: 0 as GATE LENGTH says, 5..100 % of the step, LEN_OVER into the next note (they glide) */
    int16_t lock[NLOCK][NSTEP];/* LOCK_OFF, or what this step sets the control to */
};
void programInit(Program &p);
} // namespace ar5
