/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
#include "Params.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ar5
{
static const char *const ONOFF[] = {"Off", "On"};
static const char *const KEYAMT_NAME[NKEYAMT] = {"Off", "Half", "Full"};
static const char *const GLMODE_NAME[NGLIDEMODE] = {"Fixed Rate", "Fixed Time", "Fixed Rate A", "Fixed Time A"};
const char *const LSHAPE_NAME[NLFOSHAPE] = {"Triangle", "Rev Saw", "Saw", "Square", "Random"};
const char *const FX1_NAME[NFX1] = {"Off", "BBD Delay", "Distortion", "Ring Mod"};
const char *const FX2_NAME[NFX2] = {"Off", "Chorus", "Phaser High", "Phaser Low", "Phaser M"};
const char *const KEYMODE_NAME[NKEYMODE] = {"Low", "High", "Last", "Low Retrig", "High Retrig", "Last Retrig"};
const char *const ARPMODE_NAME[NARPMODE] = {"Up", "Down", "Up + Down", "Random", "Assign"};
const char *const DIV_NAME[NTIMEDIV] = {"1/2", "1/4", "1/8 Dot", "1/8", "1/8 Swing", "1/8 Trip", "1/16", "1/16 Swing", "1/16 Trip", "1/32"};
static const char *const SEQSTART_NAME[NSEQSTART] = {"Play Button", "Held Key", "Host Play"};
const char *const LOCK_NAME[NLOCK] = {"Cutoff", "Resonance", "Decay", "Slider"};
const char *const SCALE_NAME[NSCALE] = {"Normal", "Ionian", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Aeolian", "Locrian",
    "Major Pentatonic", "Minor Pentatonic", "Whole Tone", "Diminished", "Comb. Diminished", "Altered", "Major Blues", "Minor Blues",
    "Raga Bhairav", "Raga Gamanasrama", "Raga Todi", "Hawaiian", "Ryukyu", "Miyakobushi"};
/* what the eight front pads play in each scale (semitones above the pads' C), pad for pad as on the original */
static const int8_t SCALES[NSCALE][8] = {
    {0, 2, 4, 5, 7, 9, 11, 12}, {0, 2, 4, 5, 7, 9, 11, 12}, {0, 2, 3, 5, 7, 9, 10, 12}, {0, 1, 3, 5, 7, 8, 10, 12},
    {0, 2, 4, 6, 7, 9, 11, 12}, {0, 2, 4, 5, 7, 9, 10, 12}, {0, 2, 3, 5, 7, 8, 10, 12}, {0, 1, 3, 5, 6, 8, 10, 12},
    {0, 2, 4, 7, 9, 12, 14, 16}, {0, 3, 5, 7, 10, 12, 15, 17}, {0, 2, 4, 6, 8, 10, 12, 14}, {0, 2, 3, 5, 6, 8, 9, 11},
    {0, 1, 3, 4, 6, 7, 9, 10}, {0, 1, 3, 4, 6, 8, 10, 12}, {0, 2, 3, 4, 7, 9, 12, 14}, {0, 3, 5, 6, 7, 10, 12, 15},
    {0, 1, 4, 5, 7, 8, 11, 12}, {0, 1, 4, 6, 7, 9, 11, 12}, {0, 1, 3, 6, 7, 8, 11, 12}, {0, 2, 3, 7, 9, 12, 14, 15},
    {0, 2, 5, 7, 11, 12, 16, 17}, {0, 1, 5, 7, 8, 12, 13, 17}};
int scaleNote(int scale, int pad) { return SCALES[std::clamp(scale, 0, NSCALE - 1)][pad & 7]; }

#define KN(id, nm, def) {id, nm, 0, 1000, def, K_KNOB, nullptr}
#define BI(id, nm, def) {id, nm, -500, 500, def, K_BIPOLAR, nullptr}
#define CH(id, nm, n, def, list) {id, nm, 0, (n) - 1, def, K_CHOICE, list}
#define OO(id, nm, def) {id, nm, 0, 1, def, K_ONOFF, ONOFF}

/* (the defaults are the INIT PATCH: what a plugin just opened plays) */
const ParamDef PARAMS[NPARAM] = {
    {"o1freq", "Osc 1 Freq", -24, 36, 0, K_NUM, nullptr}, KN("o1shape", "Osc 1 Shape", 500), KN("o1pw", "Osc 1 Pulse Width", 500), OO("sync", "Osc 1 Sync", 0),
    {"o2freq", "Osc 2 Freq", -24, 36, 0, K_NUM, nullptr}, BI("o2fine", "Osc 2 Fine", 35), KN("o2shape", "Osc 2 Shape", 500), KN("o2pw", "Osc 2 Pulse Width", 500),
    OO("o2key", "Osc 2 Key Follow", 1), OO("o2low", "Osc 2 Low Freq", 0), KN("slop", "Slop", 150),
    KN("mix1", "Osc 1 Level", 800), KN("mix2", "Osc 2 Level", 0), KN("sub", "Sub Level", 0), KN("noise", "Noise Level", 0),
    KN("cut", "LPF Cutoff", 700), KN("res", "LPF Resonance", 100), CH("lpkey", "LPF Key Amount", NKEYAMT, KA_HALF, KEYAMT_NAME), OO("lpvel", "LPF Velocity", 0),
    KN("hcut", "HPF Cutoff", 0), KN("hres", "HPF Resonance", 0), CH("hpkey", "HPF Key Amount", NKEYAMT, KA_OFF, KEYAMT_NAME), OO("hpvel", "HPF Velocity", 0),
    BI("lpamt", "LPF Env Amount", 150), BI("hpamt", "HPF Env Amount", 0),
    KN("fa", "Filter Attack", 0), KN("fd", "Filter Decay", 400), KN("fs", "Filter Sustain", 400), KN("fr", "Filter Release", 250),
    KN("aamt", "Amp Env Amount", 1000), OO("avel", "Amp Velocity", 1),
    KN("aa", "Amp Attack", 0), KN("ad", "Amp Decay", 450), KN("as", "Amp Sustain", 850), KN("ar", "Amp Release", 120),
    BI("eatt", "Attack (both)", 0), BI("edec", "Decay/Release (both)", 0),
    KN("lfreq", "LFO Freq", 500), OO("lsync", "LFO Sync", 0), CH("lshape", "LFO Shape", NLFOSHAPE, LS_TRI, LSHAPE_NAME), KN("lamt", "LFO Amount", 0),
    OO("l_o1", "LFO > Osc 1 Freq", 1), OO("l_o2", "LFO > Osc 2 Freq", 1), OO("l_pw", "LFO > Osc 1+2 PW", 0), OO("l_lp", "LFO > LPF Cutoff", 0),
    OO("l_hp", "LFO > HPF Cutoff", 0), OO("l_vca", "LFO > VCA", 0),
    BI("pmfenv", "Mod Filter Env Amount", 0), BI("pmosc2", "Mod Osc 2 Amount", 0),
    OO("m_o1", "Mod > Osc 1 Freq", 1), OO("m_shape", "Mod > Osc 1 Shape", 0), OO("m_pw", "Mod > Osc 1 PW", 0), OO("m_lp", "Mod > LPF Cutoff", 0), OO("m_hp", "Mod > HPF Cutoff", 0),
    KN("slider", "Slider", 0), OO("latch", "Slider Latch", 0),
    BI("s_o1", "Slider > Osc 1 Freq", 0), BI("s_o2", "Slider > Osc 2 Freq", 0), BI("s_lp", "Slider > LPF Cutoff", 250), BI("s_hp", "Slider > HPF Cutoff", 0),
    BI("s_lfo", "Slider > LFO Amount", 0), BI("s_fx1", "Slider > FX 1 Mix", 0), BI("s_fx2", "Slider > FX 2 Mix", 0),
    BI("atamt", "Aftertouch Amount", 150), OO("at_o1", "Aftertouch > Osc 1 Freq", 0), OO("at_o2", "Aftertouch > Osc 2 Freq", 0),
    OO("at_lp", "Aftertouch > LPF Cutoff", 1), OO("at_hp", "Aftertouch > HPF Cutoff", 0), OO("at_vca", "Aftertouch > VCA", 0), OO("at_lfo", "Aftertouch > LFO Amount", 0),
    OO("fxon", "Effects", 1), CH("fx1", "FX 1 Type", NFX1, F1_OFF, FX1_NAME), KN("fx1mix", "FX 1 Mix", 350), KN("fx1p1", "FX 1 Param 1", 500), KN("fx1p2", "FX 1 Param 2", 400),
    OO("fx1sync", "FX 1 Sync", 1), CH("fx2", "FX 2 Type", NFX2, F2_OFF, FX2_NAME), KN("fx2mix", "FX 2 Mix", 500), KN("fx2p1", "FX 2 Rate", 300), KN("fx2p2", "FX 2 Depth", 600),
    KN("glide", "Glide Rate", 450), CH("glmode", "Glide Mode", NGLIDEMODE, GM_FXRTA, GLMODE_NAME), OO("glon", "Glide", 0),
    CH("keymode", "Key Mode", NKEYMODE, KM_LAST, KEYMODE_NAME), {"bendrange", "Pitch Bend Range", 0, 12, 2, K_NUM, nullptr}, CH("scale", "Pad Scale", NSCALE, 0, SCALE_NAME),
    OO("arp", "Arpeggiator", 0), CH("arpmode", "Arp Mode", NARPMODE, AM_UP, ARPMODE_NAME), {"arpoct", "Arp Range", 1, 3, 1, K_NUM, nullptr}, OO("hold", "Hold", 0),
    CH("div", "Time Divide", NTIMEDIV, TD_16, DIV_NAME), KN("gatelen", "Gate Length", 500), {"seqlen", "Seq Length", 1, NSTEP, 16, K_NUM, nullptr},
    CH("seqstart", "Seq Start", NSEQSTART, SS_PLAY, SEQSTART_NAME), OO("intclock", "Internal Clock", 0), {"tempo", "Tempo", 30, 250, 120, K_NUM, nullptr},
    BI("mtune", "Master Tune", 0), KN("mvol", "Volume", 720),
};

/* the envelopes' times, measured on two Prophet-6 (the AS-1's voice): the seconds at 0, 14.3 ... 100 % of the knob */
static const float ENV_T[3][8] = {{0.002f, 0.046f, 0.125f, 0.291f, 0.688f, 1.62f, 3.127f, 5.014f},
                                  {0.007f, 0.037f, 0.117f, 0.279f, 0.709f, 2.004f, 4.994f, 10.03f},
                                  {0.135f, 0.22f, 0.36f, 0.60f, 1.39f, 4.03f, 9.63f, 20.0f}};
float envSeconds(int w, float v)
{
    const float x = std::clamp(v, 0.0f, 1.0f) * 7.0f;
    const int i = std::min(6, (int)x);
    const float a = std::log(ENV_T[w][i]), b = std::log(ENV_T[w][i + 1]);
    return std::exp(a + (b - a) * (x - (float)i));
}
/* the LFO's rate, measured on the same two: about even in Hz through the middle, into the audio range at the top */
float lfoHz(float v)
{
    static const float PC[13] = {0, .14f, .17f, .25f, .33f, .42f, .50f, .57f, .67f, .75f, .83f, .92f, 1};
    static const float HZ[13] = {0.08f, 0.39f, 0.57f, 1.44f, 2.3f, 3.8f, 4.85f, 6.3f, 7.3f, 8.6f, 21.0f, 67.0f, 350.0f};
    v = std::clamp(v, 0.0f, 1.0f);
    int i = 0;
    while (i < 11 && v > PC[i + 1]) i++;
    return HZ[i] * std::pow(HZ[i + 1] / HZ[i], (v - PC[i]) / (PC[i + 1] - PC[i]));
}
float lfoSyncDiv(int v, const char **name)
{
    static const char *const N[18] = {"32 Beats", "16 Beats", "8 Beats", "6 Beats", "4 Beats", "3 Beats", "1/2", "1/4 Dot", "1/4", "1/4 Trip", "1/8 Dot", "1/8",
                                      "1/8 Trip", "1/16 Dot", "1/16", "1/16 Trip", "1/32", "1/32 Trip"};
    static const float D[18] = {1 / 32.0f, 1 / 16.0f, 1 / 8.0f, 1 / 6.0f, 0.25f, 1 / 3.0f, 0.5f, 1 / 1.5f, 1, 1.5f, 4 / 3.0f, 2, 3, 8 / 3.0f, 4, 6, 8, 12};
    const int i = std::clamp(v * 18 / 1001, 0, 17);
    if (name) *name = N[i];
    return D[i];
}
float bbdSyncQuarters(int v, const char **name)
{
    static const char *const N[11] = {"1/64", "1/32", "1/32 Dot", "1/16", "1/16 Dot", "1/8", "1/8 Dot", "1/4", "1/4 Dot", "1/2", "1/2 Dot"};
    static const float D[11] = {0.0625f, 0.125f, 0.1875f, 0.25f, 0.375f, 0.5f, 0.75f, 1, 1.5f, 2, 3};
    const int i = std::clamp(v * 11 / 1001, 0, 10);
    if (name) *name = N[i];
    return D[i];
}
const char *fxParamName(int fx, int type, int k)
{
    static const char *const A[NFX1][2] = {{"", ""}, {"TIME", "FEEDBACK"}, {"DRIVE", "TONE"}, {"TUNE", "KEY TRACK"}};
    if (fx == 0) return A[std::clamp(type, 0, NFX1 - 1)][k & 1];
    return type == F2_OFF ? "" : (k & 1) ? "DEPTH" : "RATE";
}

static void secondsText(float s, char *out, size_t n)
{
    if (s < 0.1f) std::snprintf(out, n, "%.0f ms", (double)(s * 1000.0f));
    else if (s < 1.0f) std::snprintf(out, n, "%.0f ms", (double)(std::round(s * 100.0f) * 10.0f));
    else std::snprintf(out, n, "%.1f s", (double)s);
}
static void hzText(float hz, char *out, size_t n)
{
    if (hz < 1.0f) std::snprintf(out, n, "%.2f Hz", (double)hz);
    else if (hz < 100.0f) std::snprintf(out, n, "%.1f Hz", (double)hz);
    else if (hz < 1000.0f) std::snprintf(out, n, "%.0f Hz", (double)hz);
    else std::snprintf(out, n, "%.1f kHz", (double)(hz * 0.001f));
}

void paramText(int p, int v, char *out, int len, const int16_t *all)
{
    const size_t n = (size_t)len;
    if (p < 0 || p >= NPARAM) { std::snprintf(out, n, "%d", v); return; }
    const ParamDef &d = PARAMS[p];
    v = std::clamp(v, d.lo, d.hi);
    const char *nm = nullptr;
    const float k = (float)v * 0.001f;
    switch (p) {
    case P_O1FREQ: case P_O2FREQ: std::snprintf(out, n, "%+d st", v); return;
    case P_O2FINE: std::snprintf(out, n, "%+.0f ct", v * 0.1); return;
    case P_MTUNE: std::snprintf(out, n, "%+.0f ct", v * 0.2); return;
    case P_O1PW: case P_O2PW: std::snprintf(out, n, "%.0f %%", v * 0.1); return;
    case P_O1SHAPE: case P_O2SHAPE:
        std::snprintf(out, n, v < 20 ? "Triangle" : v < 480 ? "Tri > Saw %d" : v <= 520 ? "Saw" : v < 980 ? "Saw > Pulse %d" : "Pulse", v < 500 ? v / 5 : (v - 500) / 5);
        return;
    case P_CUT: hzText(20.0f * std::pow(1000.0f, k), out, n); return;
    case P_HCUT: if (v < 130) std::snprintf(out, n, "Off"); else hzText(10.0f * std::pow(600.0f, k), out, n); return;
    case P_FA: case P_AA: secondsText(envSeconds(0, k), out, n); return;
    case P_FD: case P_AD: secondsText(envSeconds(1, k), out, n); return;
    case P_FR: case P_AR: secondsText(envSeconds(2, k), out, n); return;
    case P_LFREQ:
        if (all && all[P_LSYNC]) { lfoSyncDiv(v, &nm); std::snprintf(out, n, "%s", nm); }
        else if (v >= 1000 && all && all[P_LSHAPE] == LS_RANDOM) std::snprintf(out, n, "Noise");
        else hzText(lfoHz(k), out, n);
        return;
    case P_FX1P1:
        if (all && all[P_FX1] == F1_BBD) {
            if (all[P_FX1SYNC]) { bbdSyncQuarters(v, &nm); std::snprintf(out, n, "%s", nm); }
            else secondsText(0.02f * std::pow(50.0f, k), out, n);
            return;
        }
        if (all && all[P_FX1] == F1_RING) { hzText(20.0f * std::pow(250.0f, k), out, n); return; }
        break;
    case P_FX1P2:
        if (all && all[P_FX1] == F1_RING) { std::snprintf(out, n, v >= 500 ? "On" : "Off"); return; }
        break;
    case P_FX2P1: hzText(0.05f * std::pow(160.0f, k), out, n); return;
    case P_BENDRANGE: std::snprintf(out, n, v == 1 ? "%d Semitone" : "%d Semitones", v); return;
    case P_ARPOCT: std::snprintf(out, n, "%d Oct", v); return;
    case P_SEQLEN: std::snprintf(out, n, v == 1 ? "%d Step" : "%d Steps", v); return;
    case P_TEMPO: std::snprintf(out, n, "%d BPM", v); return;
    case P_GATELEN: std::snprintf(out, n, "%d %%", 5 + v * 95 / 1000); return;
    default: break;
    }
    switch (d.kind) {
    case K_KNOB: std::snprintf(out, n, "%.0f %%", v * 0.1); break;
    case K_BIPOLAR: std::snprintf(out, n, v == 0 ? "0 %%" : "%+.0f %%", v * 0.2); break;
    case K_CHOICE:
    case K_ONOFF: std::snprintf(out, n, "%s", d.choice[v]); break;
    default: std::snprintf(out, n, "%d", v); break;
    }
}

/* the manual's rows (the tooltips are looked up by them) */
std::string tipName(int p)
{
    std::string s = (p >= 0 && p < NPARAM) ? PARAMS[p].name : "";
    for (auto &c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++) p.p[i] = (int16_t)PARAMS[i].def;
    static const int8_t first[16] = {48, 48, 60, 48, ST_REST, 48, 58, 60, 48, 51, 48, ST_TIE, 48, 55, 48, 58};
    for (int i = 0; i < NSTEP; i++) {
        p.step[i] = i < 16 ? first[i] : ST_REST;
        p.vel[i] = (int8_t)(i % 4 == 0 ? 112 : 92);
        p.len[i] = 0;
        for (int k = 0; k < NLOCK; k++) p.lock[k][i] = LOCK_OFF;
    }
}
} // namespace ar5
