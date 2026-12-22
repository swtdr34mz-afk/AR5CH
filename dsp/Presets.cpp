/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
#include "Presets.h"
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace ar5
{
namespace
{
struct Set { int p, v; };
struct Stp { int note, vel = 96, slew = 0, cut = LOCK_OFF, slider = LOCK_OFF; };
Program make(const char *name, std::initializer_list<Set> sets, std::initializer_list<Stp> steps = {})
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", name);
    for (auto &s : sets) p.p[s.p] = (int16_t)s.v;
    if (steps.size()) {
        int i = 0;
        for (auto &s : steps) {
            p.step[i] = (int8_t)s.note;
            p.vel[i] = (int8_t)s.vel;
            p.slew[i] = (int8_t)s.slew;
            p.lock[LK_CUT][i] = (int16_t)s.cut;
            p.lock[LK_SLIDER][i] = (int16_t)s.slider;
            i++;
        }
        p.p[P_SEQLEN] = (int16_t)i;
        for (; i < NSTEP; i++) p.step[i] = ST_REST;
    }
    return p;
}
constexpr int R = ST_REST, T = ST_TIE;
std::vector<Program> build()
{
    std::vector<Program> v;
    v.push_back(make("Init Patch", {}));
    /* SIGNATURE 1, the bass: a saw and a pulse, the triangle sub an octave under them carries the weight - it stands still
       while the two above it move. The filter opens with every hit
       and settles low; velocity decides how far. Distortion mixed in thinly, so the lows stay whole. The SLIDER opens the
       filter and brings the drive up with it - the move this synth is made for */
    v.push_back(make("SIG Kellerboden", {
        {P_O1FREQ, 0}, {P_O1SHAPE, 500}, {P_O2FREQ, 0}, {P_O2FINE, 45}, {P_O2SHAPE, 1000}, {P_O2PW, 420}, {P_SLOP, 160},
        {P_MIX1, 760}, {P_MIX2, 520}, {P_SUB, 900},
        {P_CUT, 430}, {P_RES, 300}, {P_LPAMT, 340}, {P_LPVEL, 1}, {P_LPKEY, KA_HALF},
        {P_FA, 0}, {P_FD, 330}, {P_FS, 180}, {P_FR, 120}, {P_AA, 0}, {P_AD, 520}, {P_AS, 800}, {P_AR, 60},
        {P_GLON, 1}, {P_GLIDE, 330}, {P_GLMODE, GM_FXTMA},
        {P_FX1, F1_DIST}, {P_FX1MIX, 300}, {P_FX1P1, 450}, {P_FX1P2, 560},
        {P_S_LP, 300}, {P_S_FX1, 260}, {P_MVOL, 660}}));
    /* SIGNATURE 2, the lead: OSC 1 synced to OSC 2, its pitch pushed by the filter envelope through MODULATION, so every
       note tears open and closes again; vibrato from the wheel; the bucket brigade behind it in dotted eighths, the
       chorus making it wide. The SLIDER bends OSC 1 alone: under sync that is a new timbre, not a new note */
    v.push_back(make("SIG Hinterhof Lead", {
        {P_O1FREQ, 7}, {P_O1SHAPE, 560}, {P_SYNC, 1}, {P_O2FREQ, 0}, {P_O2SHAPE, 500}, {P_SLOP, 220},
        {P_MIX1, 760}, {P_MIX2, 260}, {P_SUB, 200},
        {P_CUT, 640}, {P_RES, 180}, {P_LPAMT, 200}, {P_LPKEY, KA_HALF}, {P_HCUT, 260},
        {P_PMFENV, 230}, {P_M_O1, 1},
        {P_FA, 60}, {P_FD, 420}, {P_FS, 260}, {P_FR, 260}, {P_AA, 30}, {P_AD, 600}, {P_AS, 860}, {P_AR, 260},
        {P_LFREQ, 545}, {P_L_O1, 1}, {P_L_O2, 1}, {P_GLON, 1}, {P_GLIDE, 420}, {P_GLMODE, GM_FXRTA},
        {P_FX1, F1_BBD}, {P_FX1SYNC, 1}, {P_FX1P1, 600}, {P_FX1P2, 380}, {P_FX1MIX, 200},
        {P_FX2, F2_CHORUS}, {P_FX2MIX, 420}, {P_FX2P1, 280}, {P_FX2P2, 520},
        {P_S_O1, 210}, {P_S_LP, 90}, {P_MVOL, 860}}));
    /* SIGNATURE 3, the sequence: sixteen steps that slide into each other, a cutoff locked on the accents, one step
       pushing the slider by itself. OSC 2 at audio rate on the filter roughens the edge. Press PLAY; a key transposes it */
    v.push_back(make("SIG Nachtschicht", {
        {P_O1SHAPE, 500}, {P_O2FREQ, 12}, {P_O2SHAPE, 0}, {P_O2FINE, 0}, {P_MIX1, 780}, {P_MIX2, 0}, {P_SUB, 560}, {P_SLOP, 120},
        {P_CUT, 380}, {P_RES, 680}, {P_LPAMT, 260}, {P_LPVEL, 1}, {P_LPKEY, KA_HALF},
        {P_PMOSC2, 120}, {P_M_O1, 0}, {P_M_LP, 1},
        {P_FA, 0}, {P_FD, 210}, {P_FS, 0}, {P_FR, 100}, {P_AA, 0}, {P_AD, 480}, {P_AS, 700}, {P_AR, 40},
        {P_DIV, TD_16}, {P_GATELEN, 480}, {P_TEMPO, 128},
        {P_FX1, F1_BBD}, {P_FX1SYNC, 1}, {P_FX1P1, 600}, {P_FX1P2, 420}, {P_FX1MIX, 160},
        {P_FX2, F2_PHASERL}, {P_FX2MIX, 300}, {P_FX2P1, 130}, {P_FX2P2, 700},
        {P_S_LP, 220}, {P_S_FX1, 180}, {P_MVOL, 780}},
        {{36, 118, 0, 470}, {36, 80}, {48, 96, 1}, {R}, {36, 104}, {39, 84}, {51, 112, 1, 540}, {T},
         {36, 118, 0, 470}, {R}, {34, 90}, {46, 100, 1}, {36, 96}, {48, 110, 0, 600, 550}, {43, 84}, {41, 92, 1}}));
    return v;
}
const std::vector<Program> &all()
{
    static const std::vector<Program> v = build();
    return v;
}
} // namespace
const int NFACTORY = (int)all().size();
const Program *const FACTORY = all().data();
} // namespace ar5
