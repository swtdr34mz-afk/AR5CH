/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
#include "Engine.h"
#include "Finish.h"
#include "Fx.h"
#include "swtd_vcm.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace ar5
{
/* the oscillators' tables: a Kaiser-windowed sinc (cutoff 0.9 of Nyquist, beta 8) over 16 samples, integrated once
 * (the band-limited step) and its residual once more (the ramp's), at 1024 points a sample. Made once, shared */
const float *blepTables()
{
    static const std::vector<float> t = [] {
        const int H = BL_H, OSN = BL_OS, N = BL_N;
        const double fc = 0.9, beta = 8.0, pi = 3.14159265358979323846;
        auto i0 = [](double x) {
            double s = 1, term = 1;
            for (int k = 1; k < 60; k++) { term *= (x / (2 * k)) * (x / (2 * k)); s += term; }
            return s;
        };
        std::vector<double> h((size_t)N), B((size_t)N), Q((size_t)N);
        for (int i = 0; i < N; i++) {
            const double x = -H + (double)i / OSN, r = x / H, w = std::fabs(r) <= 1 ? i0(beta * std::sqrt(1 - r * r)) / i0(beta) : 0;
            h[(size_t)i] = fc * (x == 0 ? 1.0 : std::sin(pi * fc * x) / (pi * fc * x)) * w;
        }
        double acc = 0;
        for (int i = 1; i < N; i++) B[(size_t)i] = (acc += 0.5 * (h[(size_t)i - 1] + h[(size_t)i]) / OSN);
        const double total = B[(size_t)(2 * H * OSN)];
        for (auto &b : B) b /= total;
        acc = 0;
        for (int i = 1; i < N; i++) {
            const double x0 = -H + (double)(i - 1) / OSN, x1 = -H + (double)i / OSN;
            double e0 = B[(size_t)i - 1] - (x0 >= 0 ? 1.0 : 0.0), e1 = B[(size_t)i] - (x1 >= 0 ? 1.0 : 0.0);
            if (x0 < 0 && x1 >= 0) e0 = B[(size_t)i - 1];
            Q[(size_t)i] = (acc += 0.5 * (e0 + e1) / OSN);
        }
        const double drift = Q[(size_t)(2 * H * OSN)];
        std::vector<float> out((size_t)(2 * N));
        for (int i = 0; i < N; i++) {
            out[(size_t)i] = (float)B[(size_t)i];
            out[(size_t)(N + i)] = (float)(Q[(size_t)i] - drift * std::min(1.0, (double)i / (2 * H * OSN)));
        }
        out[(size_t)N - 1] = 1.0f;
        out[(size_t)(2 * N) - 1] = 0.0f;
        return out;
    }();
    return t.data();
}

namespace
{
constexpr int BLOCK = 16;
constexpr long NOSTEP = -0x7fffffffL;                                   /* (no step yet; -1 is one, before the song starts) */
/* the clock's steps a quarter note, and how much of a pair the first step takes (swing) */
const float SPQ[NTIMEDIV] = {0.5f, 1.0f, 1.0f / 0.75f, 2.0f, 2.0f, 3.0f, 4.0f, 4.0f, 6.0f, 8.0f};
inline bool swung(int div) { return div == TD_8S || div == TD_16S; }
inline float sqSign(float x) { return x * std::fabs(x); }
inline float kOf(float tau, float sr) { return 1.0f - std::exp(-1.0f / (std::max(1e-5f, tau) * sr)); }
inline float tanR(float w)                       /* (good up to the top of the cutoff's range) */
{
    const float w2 = w * w;
    return w * (135135.0f + w2 * (-17325.0f + w2 * 378.0f)) / (135135.0f + w2 * (-62370.0f + w2 * (3150.0f - w2 * 28.0f)));
}

/* ------------------------------------------------------------- the oscillators --- */
/* TRIANGLE (shape 0) - SAW (0.5) - PULSE (1), crossfaded, the pulse's DC taken out */
struct Wave {
    float wt = 0, ws = 1, wp = 0, pw = 0.5f, dc = 0;
    void set(float shape, float width)
    {
        shape = clampf(shape, 0.0f, 1.0f);
        pw = clampf(width, 0.004f, 0.996f);
        if (shape < 0.5f) { ws = shape * 2.0f; wt = 1.0f - ws; wp = 0.0f; }
        else { wp = (shape - 0.5f) * 2.0f; ws = 1.0f - wp; wt = 0.0f; }
        dc = wp * (2.0f * pw - 1.0f);
    }
    inline float at(float ph) const
    {
        float y = ws * (2.0f * ph - 1.0f) - dc;
        if (wt > 0.0f) y += wt * (1.0f - 4.0f * std::fabs(ph - 0.5f));
        if (wp > 0.0f) y += ph < pw ? wp : -wp;
        return y;
    }
};
struct Osc {
    float ph = 0.0f;
    BlRing r{};
    inline float slope(const Wave &w, float p, float inc) const { return w.wt * (p < 0.5f ? 4.0f : -4.0f) * inc; }
    /* reset >= 0: hard sync, that many samples ago. wrapped (wd: how long ago): the phase came round */
    inline float tick(const float *tab, const Wave &w, float inc, float reset, bool &wrapped, float &wd)
    {
        const float old = ph;
        float p = old + inc;
        wrapped = false;
        if (reset >= 0.0f) {
            float pr = old + inc * (1.0f - reset);
            if (pr >= 1.0f) pr -= 1.0f;
            r.add(tab, w.at(0.0f) - w.at(pr), reset, 0);
            if (w.wt > 0.0f) r.add(tab, slope(w, 0.0f, inc) - slope(w, pr, inc), reset, 1);
            p = inc * reset;
            wrapped = true;
            wd = reset;
        } else if (p >= 1.0f) {
            p -= 1.0f;
            wrapped = true;
            wd = minf(p / inc, 0.999f);
            if (w.wp > 0.0f && old < w.pw)                             /* (a very wide pulse: falls and rises in one sample) */
                r.add(tab, -2.0f * w.wp, minf((p + 1.0f - w.pw) / inc, 0.999f), 0);
            r.add(tab, 2.0f * w.wp - 2.0f * w.ws, wd, 0);
            if (w.wt > 0.0f) r.add(tab, 8.0f * w.wt * inc, wd, 1);
            if (w.wp > 0.0f && p >= w.pw) r.add(tab, -2.0f * w.wp, minf((p - w.pw) / inc, 0.999f), 0);
        } else {
            if (w.wp > 0.0f && old < w.pw && p >= w.pw) r.add(tab, -2.0f * w.wp, minf((p - w.pw) / inc, 0.999f), 0);
            if (w.wt > 0.0f && old < 0.5f && p >= 0.5f) r.add(tab, -8.0f * w.wt * inc, minf((p - 0.5f) / inc, 0.999f), 1);
        }
        ph = p;
        return r.out(w.at(p));
    }
};

/* --------------------------------------------------------------- the envelopes --- */
/* an RC's curve: the attack aims past the top (1.3) and turns at 1; decay and release fall to where they go */
struct Env {
    enum { IDLE, ATT, DEC, REL };
    float v = 0.0f, kA = 0.01f, kD = 0.001f, kR = 0.001f, sus = 0.7f;
    int st = IDLE;
    void on() { st = ATT; }
    void off() { if (st != IDLE) st = REL; }
    inline float tick()
    {
        switch (st) {
        case ATT: v += (1.3f - v) * kA; if (v >= 1.0f) { v = 1.0f; st = DEC; } break;
        case DEC: v += (sus - v) * kD; break;
        case REL: v -= v * kR; if (v < 3.2e-4f) { v = 0.0f; st = IDLE; } break;
        default: break;
        }
        return v;
    }
};

/* ------------------------------------------------------------------ the filters --- */
/* a stage's curve: L tanh(x / L) */
inline float stage(float x)
{
    const float L = 1.2f, t = x * (1.0f / L);
    if (t > 3.0f) return L;
    if (t < -3.0f) return -L;
    const float t2 = t * t;
    return L * t * (27.0f + t2) / (27.0f + 9.0f * t2);
}
/* the mixer runs hot into the filter, a little lopsided (even harmonics): one oscillator already leans on it, two and
 * the sub press into each other as in one circuit - denser and rounder, not louder */
inline float hot(float in)
{
    const float h = in * 2.3f;
    return 0.92f * softT((h + 0.10f * h * h) * (1.0f / 1.5f));
}
struct Ladder {
    float s1 = 0, s2 = 0, s3 = 0, s4 = 0;
    inline float run(float x, float G, float ig, float G4, float k)
    {
        const float drv = 1.4f, G2 = G * G;
        const float S = (G2 * G * s1 + G2 * s2 + G * s3 + s4) * ig;
        float u = sat((x - k * S) * G4 * drv) * (1.0f / drv);
        float rs = stage(u - s1) * G, y1 = rs + s1;
        s1 = y1 + rs;
        rs = stage(y1 - s2) * G;
        const float y2 = rs + s2;
        s2 = y2 + rs;
        rs = stage(y2 - s3) * G;
        const float y3 = rs + s3;
        s3 = y3 + rs;
        rs = stage(y3 - s4) * G;
        const float y4 = rs + s4;
        s4 = y4 + rs;
        return y4;
    }
    void flush() { s1 = flushDn(s1); s2 = flushDn(s2); s3 = flushDn(s3); s4 = flushDn(s4); }
};

/* a value following its target in two stages: an S-curve, no zipper */
struct Glide2 {
    float a = 0.0f, b = 0.0f;
    bool init = false;
    inline float run(float t, float k) { a += (t - a) * k; b += (a - b) * k; return b; }
    void to(float t) { if (!init) { a = b = t; init = true; } }
};

/* the output stage: a little weight under 120 Hz, a guard against shrill highs, a limiter that rides the gain
 * (never past -3 dBFS) */
struct Out {
    float sr = 0, warmK = 0, hfK = 0, limK = 0, limA = 0, warm[2] = {}, lp[2][3] = {}, hfE = 0, g = 1, dx[2] = {}, dy[2] = {};
    void prepare(float s)
    {
        *this = Out();
        sr = s;
        warmK = 1.0f - std::exp(-2.0f * PI * 120.0f / s);
        hfK = 1.0f - std::exp(-2.0f * PI * 6000.0f / s);
        limK = 1.0f - std::exp(-1.0f / (0.15f * s));
        limA = 1.0f - std::exp(-1.0f / (0.0008f * s));
    }
    static inline float knee(float x, float t, float c)
    {
        const float a = std::fabs(x);
        if (a <= t) return x;
        const float r = c - t, y = t + r * softT((a - t) / r);
        return x < 0.0f ? -y : y;
    }
    inline bool run(float &l, float &r)
    {
        if (!std::isfinite(l) || !std::isfinite(r)) { const float s = sr; prepare(s); l = r = 0.0f; return false; }
        float x[2] = {l, r}, lo[2];
        for (int c = 0; c < 2; c++) {
            const float y = x[c] - dx[c] + 0.9995f * dy[c];             /* (no DC) */
            dx[c] = x[c];
            dy[c] = flushDn(y);
            warm[c] = flushDn(warm[c] + (y - warm[c]) * warmK);
            x[c] = lo[c] = knee(y + 0.22f * warm[c], 0.9f, 1.3f);
            for (float &z : lp[c]) { z = flushDn(z + (lo[c] - z) * hfK); lo[c] = z; }
        }
        const float hl = x[0] - lo[0], hr = x[1] - lo[1], a = maxf(std::fabs(hl), std::fabs(hr));
        hfE = a > hfE ? hfE + (a - hfE) * 0.02f : flushDn(hfE * 0.9995f);
        const float cut = clampf((hfE - 0.25f) * 2.5f, 0.0f, 0.85f);
        x[0] -= cut * hl;
        x[1] -= cut * hr;
        const float pk = maxf(std::fabs(x[0]), std::fabs(x[1])), want = pk > 0.62f ? 0.62f / pk : 1.0f;
        g += (want - g) * (want < g ? limA : limK);
        l = knee(x[0] * g, 0.67f, 0.707f);
        r = knee(x[1] * g, 0.67f, 0.707f);
        return true;
    }
};
} // namespace

struct Engine::Impl {
    /* the voice */
    Osc o1, o2;
    Env fe, ae;
    Ladder lp;
    HalfBand hb;
    float h1 = 0, h2 = 0, flip = 0, subd[16] = {};
    int subw = 0;
    bool gate = false;
    int note = 60;
    float vel = 1.0f, velSm = 1.0f, pitch = 60.0f, glide = 0.0f;         /* (glide: semitones a sample; 0: at once) */
    float topS = 0, bodyS = 0;                                           /* (the oscillators' own tone: top rounded, body up) */
    float dr1 = 0, dr2 = 0, dw1 = 0, dw2 = 0;
    int drN = 0;
    uint32_t rng = 0x9E3779B9u;
    swtd_vcm_card_t vcm[6];
    /* the controls, eased */
    Glide2 cut, res, hcut, hres, m1, m2, sub, noise, sh1, sh2, pw1, pw2, lpA, hpA, pmF, pmO, lfoA, sld, vol, amp, wheel, bendS, press, cc;
    /* the LFO */
    float lph = 0, lsh = 0, lval = 0;
    /* the keys: held in the order played; under HOLD the last chord stays */
    int held[16] = {}, nHeld = 0, latch[16] = {}, nLatch = 0;
    float hvel[128] = {};
    bool susp[128] = {}, sus = false;
    /* the arpeggio */
    int arp[48] = {}, nArp = 0, arpI = -1, arpDir = 1;
    /* the sequence */
    bool run = false, rec = false, wait = false;                         /* (wait: the host stopped it) */
    int recPos = 0, recN = 0, transpose = 0;
    int lk[NLOCK] = {LOCK_OFF, LOCK_OFF, LOCK_OFF, LOCK_OFF};
    /* the clock */
    bool wasActive = false;
    int playing = -1;                                                    /* (the note the clock holds) */
    double freePos = 0.0, hostPpq = 0.0, hostBpm = 120.0, beatPos = 0.0;
    long lastStep = NOSTEP, top = 0;                                     /* (top: the host's step RESTART made the first) */
    bool toTop = false;
    bool over = false, full = false;                                     /* (the note reaches into the next; GATE LENGTH at its end) */
    int stepIdx = -1, clkN = 0;
    bool hostPlaying = false;
    int chgI[80] = {}, chgV[80] = {}, nChg = 0;
    float bend = 0, mod = 0, at = 0, cc74 = 0.5f;
    Fx fx;
    Finish finish;
    Out out;
    int quiet = 0;
    void change(int i, int v) { if (nChg < 80) { chgI[nChg] = i; chgV[nChg] = v; nChg++; } }
};

Engine::Engine()
{
    programInit(prog);
    d = new Impl();
    setVcm(0.5f);
}
Engine::~Engine() { delete d; }

void Engine::prepare(double s)
{
    sr = (float)s;
    blepTables();
    d->fx.prepare(sr);
    d->finish.prepare(s);
    d->out.prepare(sr);
    d->rng = 0x9E3779B9u;
    d->dr1 = d->dr2 = d->dw1 = d->dw2 = 0.0f;
    d->drN = 0;
    d->lph = d->lsh = 0.0f;
    d->pitch = 60.0f;
    d->flip = 0.0f;
    d->velSm = 0.8f;
    d->topS = d->bodyS = 0.0f;
    panic();
}
/* (a mono's one card: taken from a set of six, so it has a character of its own) */
void Engine::setVcm(float amount) { swtd_vcm_make(d->vcm, 6, 1, swtd_vcm_seed("ar5ch"), amount); }

void Engine::setProgram(const Program &p) { prog = p; for (int &l : d->lk) l = LOCK_OFF; }

/* ============================================================== the voice: start, stop === */
static int pick(const Engine::Impl &D, const Program &P)                  /* the key that sounds, by KEY MODE (-1 none) */
{
    const int *k = P.p[P_HOLD] ? D.latch : D.held, n = P.p[P_HOLD] ? D.nLatch : D.nHeld;
    if (n == 0) return -1;
    switch (P.p[P_KEYMODE] % 3) {
    case KM_LOW: return *std::min_element(k, k + n);
    case KM_HIGH: return *std::max_element(k, k + n);
    default: return k[n - 1];
    }
}
static void lineOn(Engine::Impl &D, const Program &P, float sr, int note, float vel, bool legato, bool slew = false, bool forceNoTrig = false, bool bound = false)
{
    note = std::clamp(note, 0, 127);
    const float dist = std::fabs((float)note - D.pitch);
    D.glide = 0.0f;
    const int gm = P.p[P_GLMODE];
    const bool g = P.p[P_GLON] && P.p[P_GLIDE] > 0 && (legato || bound || gm < GM_FXRTA);
    if ((g || slew) && dist > 0.001f) {
        const float t = g ? 0.004f * std::pow(1250.0f, (float)P.p[P_GLIDE] * 0.001f) : 0.055f;   /* (4 ms .. 5 s; a slewed step alone: 55 ms) */
        const bool rate = g && (gm == GM_FXRATE || gm == GM_FXRTA);
        D.glide = (rate ? 12.0f : dist) / (t * sr);
    }
    if (D.glide == 0.0f) D.pitch = (float)note;
    D.note = note;
    D.vel = vel;
    if (!forceNoTrig && (!legato || P.p[P_KEYMODE] >= KM_LOWR)) { D.fe.on(); D.ae.on(); }
    if (P.p[P_LSYNC] && !legato && !forceNoTrig) D.lph = P.p[P_LSHAPE] == LS_TRI ? 0.25f : 0.0f;   /* (synced: from its start with every new phrase) */
    D.gate = true;
}
static void lineOff(Engine::Impl &D)
{
    D.gate = false;
    D.fe.off();
    D.ae.off();
}

static bool seqActive(const Engine::Impl &D, const Program &P)
{
    if (D.rec) return false;
    const int s = P.p[P_SEQSTART];
    return D.run || (s == SS_KEY && (P.p[P_HOLD] ? D.nLatch : D.nHeld) > 0) || (s == SS_HOST && D.hostPlaying);
}
static bool seqArmed(const Engine::Impl &D, const Program &P) { return !D.rec && (seqActive(D, P) || P.p[P_SEQSTART] == SS_KEY); }

static void rebuildArp(Engine::Impl &D, const Program &P)
{
    const int *src = P.p[P_HOLD] ? D.latch : D.held, n = P.p[P_HOLD] ? D.nLatch : D.nHeld;
    int base[16];
    std::copy(src, src + n, base);
    if (P.p[P_ARPMODE] != AM_ASSIGN) std::sort(base, base + n);
    int m = 0;
    for (int o = 0; o < std::clamp((int)P.p[P_ARPOCT], 1, 3); o++)
        for (int i = 0; i < n; i++) D.arp[m++] = std::min(127, base[i] + 12 * o);
    D.nArp = m;
    if (D.arpI >= m) D.arpI = m - 1;
}
static int arpNext(Engine::Impl &D, const Program &P)
{
    const int n = D.nArp;
    if (n <= 0) return -1;
    switch (P.p[P_ARPMODE]) {
    case AM_DOWN: D.arpI = D.arpI <= 0 ? n - 1 : D.arpI - 1; break;
    case AM_UPDOWN:
        if (n == 1 || D.arpI < 0) { D.arpI = 0; D.arpDir = 1; break; }
        D.arpI += D.arpDir;
        if (D.arpI >= n) { D.arpI = n - 2; D.arpDir = -1; }
        if (D.arpI < 0) { D.arpI = 1; D.arpDir = 1; }
        break;
    case AM_RANDOM: D.arpI = (int)(rndU(D.rng) % (uint32_t)n); break;
    default: D.arpI = (D.arpI + 1) % n; break;
    }
    return D.arp[std::clamp(D.arpI, 0, n - 1)];
}
/* the clock lets go: whatever keys are still down take over again (unless they drive the arp or the sequence) */
static void clockStop(Engine::Impl &D, const Program &P, float sr)
{
    if (D.playing >= 0 || D.gate) lineOff(D);
    D.playing = -1;
    for (int &l : D.lk) l = LOCK_OFF;
    if (!P.p[P_ARP] && !seqArmed(D, P))
        if (const int k = pick(D, P); k >= 0) lineOn(D, P, sr, k, D.hvel[k], false);
}

void Engine::setParam(int p, int v)
{
    if (p < 0 || p >= NPARAM || prog.p[p] == v) return;
    prog.p[p] = (int16_t)v;
    Impl &D = *d;
    if (p == P_HOLD) {
        if (v) { std::copy(D.held, D.held + D.nHeld, D.latch); D.nLatch = D.nHeld; }
        rebuildArp(D, prog);
        if (!v && !prog.p[P_ARP] && !seqArmed(D, prog) && D.gate && D.nHeld == 0) lineOff(D);
    } else if (p == P_ARP) {
        rebuildArp(D, prog);
        if (v) { if (D.gate && D.playing < 0) lineOff(D); }
        else clockStop(D, prog, sr);
    } else if (p == P_ARPMODE || p == P_ARPOCT)
        rebuildArp(D, prog);
}
void Engine::setStep(int i, int v) { if (i >= 0 && i < NSTEP) prog.step[i] = (int8_t)std::clamp(v, -2, 127); }
void Engine::setStepVel(int i, int v) { if (i >= 0 && i < NSTEP) prog.vel[i] = (int8_t)std::clamp(v, 1, 127); }
void Engine::setStepSlew(int i, int v) { if (i >= 0 && i < NSTEP) prog.slew[i] = v ? 1 : 0; }
void Engine::setStepLen(int i, int v) { if (i >= 0 && i < NSTEP) prog.len[i] = (int8_t)(v <= 0 ? 0 : v > 100 ? LEN_OVER : std::max(5, v)); }
void Engine::setStepLock(int k, int i, int v) { if (i >= 0 && i < NSTEP && k >= 0 && k < NLOCK) prog.lock[k][i] = (int16_t)std::clamp(v, -1, 1000); }

int Engine::takeStepChange(int &value)
{
    if (d->nChg == 0) return -1;
    const int i = d->chgI[0];
    value = d->chgV[0];
    d->nChg--;
    std::memmove(d->chgI, d->chgI + 1, sizeof(int) * (size_t)d->nChg);
    std::memmove(d->chgV, d->chgV + 1, sizeof(int) * (size_t)d->nChg);
    return i;
}

/* ========================================================================== MIDI === */
static void recordStep(Engine::Impl &D, Engine &E, int value, float vel)
{
    if (D.recPos >= NSTEP) D.recPos = 0;
    E.setStep(D.recPos, value);
    E.setStepVel(D.recPos, std::max(1, (int)std::lround(vel * 127.0f)));
    E.setStepSlew(D.recPos, 0);
    E.setStepLen(D.recPos, 0);
    D.change(D.recPos, value + 256 * std::max(1, (int)std::lround(vel * 127.0f)));
    D.change(128 + D.recPos, 0);
    D.recPos++;
    D.recN = std::min(NSTEP, std::max(D.recN, D.recPos));
}

void Engine::noteOn(int, int note, float vel)
{
    Impl &D = *d;
    if (note < 0 || note > 127) return;
    D.susp[note] = false;
    D.hvel[note] = vel;
    auto drop = [note](int *k, int &n) { for (int i = 0; i < n; i++) if (k[i] == note) { std::memmove(k + i, k + i + 1, sizeof(int) * (size_t)(n - i - 1)); n--; break; } };
    auto push = [note](int *k, int &n) { if (n == 16) { std::memmove(k, k + 1, sizeof(int) * 15); n--; } k[n++] = note; };
    const bool first = D.nHeld == 0;
    drop(D.held, D.nHeld);
    push(D.held, D.nHeld);
    if (prog.p[P_HOLD]) {
        if (first) D.nLatch = 0;                                          /* (a new chord replaces the old one) */
        drop(D.latch, D.nLatch);
        push(D.latch, D.nLatch);
    }
    if (D.rec) {
        recordStep(D, *this, note, vel);
        lineOn(D, prog, sr, note, vel, false);
        return;
    }
    if (seqArmed(D, prog)) { D.transpose = note - 60; return; }
    if (prog.p[P_ARP]) { rebuildArp(D, prog); return; }
    if (pick(D, prog) == note) lineOn(D, prog, sr, note, vel, D.gate);
}

void Engine::noteOff(int, int note)
{
    Impl &D = *d;
    if (note < 0 || note > 127) return;
    if (D.sus) { D.susp[note] = true; return; }
    int at = -1;
    for (int i = 0; i < D.nHeld; i++) if (D.held[i] == note) at = i;
    if (at < 0) return;
    std::memmove(D.held + at, D.held + at + 1, sizeof(int) * (size_t)(D.nHeld - at - 1));
    D.nHeld--;
    if (D.rec) { if (D.nHeld == 0) lineOff(D); return; }
    if (prog.p[P_HOLD]) return;                                           /* (it stays) */
    if (seqArmed(D, prog)) { if (D.nHeld > 0) D.transpose = D.held[D.nHeld - 1] - 60; return; }
    if (prog.p[P_ARP]) { rebuildArp(D, prog); return; }
    const int k = pick(D, prog);
    if (k < 0) lineOff(D);
    else if (k != D.note) lineOn(D, prog, sr, k, D.hvel[k], true);        /* back to a key still held */
}

int Engine::lineNote() const { return d->gate ? d->note : -1; }
void Engine::bend(int, float v) { d->bend = v; }
void Engine::modWheel(int, float v) { d->mod = v; }
void Engine::pressure(int, float v) { d->at = v; }
void Engine::cutoffCC(int, float v) { d->cc74 = v; }
void Engine::sustain(int, bool on)
{
    d->sus = on;
    if (!on)
        for (int n = 0; n < 128; n++)
            if (d->susp[n]) { d->susp[n] = false; noteOff(1, n); }
}
void Engine::allOff()
{
    Impl &D = *d;
    D.nHeld = D.nLatch = D.nArp = 0;
    D.sus = false;
    std::memset(D.susp, 0, sizeof D.susp);
    D.arpI = -1;
    if (!D.hostPlaying) D.run = false;                                   /* (hosts send this at a loop's end, too: the sequence goes on) */
    D.rec = false;
    D.playing = -1;
    D.wasActive = D.over = D.full = false;                               /* (whatever starts next, starts at its beginning) */
    D.transpose = 0;
    for (int &l : D.lk) l = LOCK_OFF;
    lineOff(D);
}
void Engine::panic()
{
    allOff();
    Impl &D = *d;
    D.run = D.wait = false;
    D.fe = Env();
    D.ae = Env();
    D.lp = Ladder();
    D.hb = HalfBand();
    D.o1 = Osc();
    D.o2 = Osc();
    D.h1 = D.h2 = 0.0f;
    std::memset(D.subd, 0, sizeof D.subd);
    D.bend = D.mod = D.at = 0.0f;
    D.cc74 = 0.5f;
    for (Glide2 *g : {&D.cut, &D.res, &D.hcut, &D.hres, &D.m1, &D.m2, &D.sub, &D.noise, &D.sh1, &D.sh2, &D.pw1, &D.pw2, &D.lpA, &D.hpA, &D.pmF, &D.pmO,
                      &D.lfoA, &D.sld, &D.vol, &D.amp, &D.wheel, &D.bendS, &D.press, &D.cc}) *g = Glide2();
    D.fx.clear();
    D.finish.clear();
    D.out.prepare(sr);
    D.quiet = 1 << 28;
}
void Engine::host(bool playing, double ppq, double bpm)
{
    Impl &D = *d;
    if (D.hostPlaying && !playing) {
        const bool clocked = D.wasActive, held = prog.p[P_HOLD] && D.nLatch > 0;
        if (D.run) { D.run = false; D.wait = true; }
        D.nLatch = 0;
        rebuildArp(D, prog);
        if (clocked || held) {                                           /* (and no key takes over: its note off is on its way) */
            lineOff(D);
            D.playing = -1;
            D.wasActive = false;
            for (int &l : D.lk) l = LOCK_OFF;
        }
    } else if (!D.hostPlaying && playing) {
        if (D.wait && !D.rec) { D.run = true; D.transpose = 0; }
        D.wait = D.toTop = false;
        D.top = 0;
        D.lastStep = NOSTEP;                                             /* (running already: from here on in the host's bar) */
    }
    d->hostPlaying = playing;
    d->hostPpq = ppq;
    if (bpm > 10.0 && bpm < 1000.0) d->hostBpm = bpm;
}

void Engine::button(int b)
{
    Impl &D = *d;
    switch (b) {
    case B_PLAY:
        if (D.rec) button(B_REC);
        D.run = !D.run;
        D.wait = false;
        if (D.run) { if (D.gate) lineOff(D); D.transpose = 0; }
        break;
    case B_REC:
        if (D.rec) {
            D.rec = false;
            if (D.recN > 0) { D.change(NSTEP, D.recN); prog.p[P_SEQLEN] = (int16_t)D.recN; }
            lineOff(D);
        } else {
            if (D.gate) lineOff(D);
            D.rec = true;
            D.run = D.wait = false;
            D.recPos = D.recN = 0;
        }
        break;
    case B_RESTART: D.toTop = true; D.freePos = 0.0; D.lastStep = NOSTEP; D.stepIdx = -1; D.arpI = -1; D.arpDir = 1; break;
    case B_REST: if (D.rec) recordStep(D, *this, ST_REST, 0.75f); break;
    case B_TIE: if (D.rec) recordStep(D, *this, ST_TIE, 0.75f); break;
    case B_SLEW:
        if (D.rec && D.recPos > 0) { const int s = D.recPos - 1; setStepSlew(s, !prog.slew[s]); D.change(128 + s, prog.slew[s]); }
        break;
    case B_CLEAR: {
        Program z;
        programInit(z);
        for (int i = 0; i < NSTEP; i++) prog.step[i] = ST_REST;
        std::memcpy(prog.vel, z.vel, sizeof z.vel);
        std::memcpy(prog.slew, z.slew, sizeof z.slew);
        std::memcpy(prog.len, z.len, sizeof z.len);
        std::memcpy(prog.lock, z.lock, sizeof z.lock);
        D.nChg = 0;
        D.change(-2, 0);
        break;
    }
    default: break;
    }
}

/* ======================================================================= the sound === */
void Engine::render(float *L, float *R, int n)
{
    Impl &D = *d;
    const Program &P = prog;
    const float *tab = blepTables();
    const double bpm = P.p[P_INTCLOCK] ? (double)P.p[P_TEMPO] : D.hostBpm;
    const bool hostClock = D.hostPlaying && !P.p[P_INTCLOCK];
    D.beatPos = hostClock ? D.hostPpq : D.beatPos + bpm / 60.0 * (double)n / (double)sr;
    beatShow = (float)(D.beatPos - std::floor(D.beatPos));

    const bool clockOn = seqActive(D, P) || (P.p[P_ARP] && D.nArp > 0 && !D.rec);
    if (!clockOn && !D.gate && D.ae.st == Env::IDLE && !D.wasActive && D.quiet > (int)(3.0f * sr)) {   /* nothing plays: nothing costs */
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);
        envShow = 0.0f;
        gateShow = runShow = false;
        waitShow = D.wait;
        recShow = D.rec;
        stepShow = D.rec ? D.recPos % NSTEP : -1;
        lfoShow = 0.0f;
        return;
    }

    auto K = [&](int i) { return (float)P.p[i] * 0.001f; };               /* 0..1 */
    auto B = [&](int i) { return (float)P.p[i] * 0.002f; };               /* -1..1 */
    const auto &card = D.vcm[0];
    const auto &card2 = D.vcm[1];
    const float ks = 1.0f - std::exp(-1.0f / (0.005f * sr));               /* (the controls: 2 x 5 ms) */
    const float gateLen = 0.05f + 0.95f * K(P_GATELEN);
    const int div = std::clamp((int)P.p[P_DIV], 0, NTIMEDIV - 1), seqLen = std::clamp((int)P.p[P_SEQLEN], 1, NSTEP);
    const bool os2 = sr < 70000.0f;
    const float wLp = PI / (sr * (os2 ? 2.0f : 1.0f));
    const float topK = 1.0f - std::exp(-2.0f * PI * 8500.0f / sr), bodyK = 1.0f - std::exp(-2.0f * PI * 380.0f / sr);
    const float noiseG = std::sqrt(sr / 44100.0f);
    float peakOut = 0.0f;

    for (int at = 0; at < n; at += BLOCK) {
        const int m = std::min(BLOCK, n - at);
        /* ---- the clock: the arpeggio's and the sequence's steps */
        const bool seq = seqActive(D, P), act = seq || (P.p[P_ARP] && D.nArp > 0 && !D.rec);
        if (act && !D.wasActive) { D.freePos = 0.0; D.lastStep = NOSTEP; D.arpI = -1; D.arpDir = 1; D.stepIdx = -1; D.clkN = 0; D.over = D.full = false; if (D.gate) lineOff(D); D.playing = -1; }
        if (!act && D.wasActive) clockStop(D, P, sr);
        D.wasActive = act;
        if (act) {
            double pos;
            const double spq = (double)SPQ[div];
            if (hostClock) pos = (D.hostPpq + (double)at / (double)sr * bpm / 60.0) * spq;
            else { pos = D.freePos; D.freePos += (double)m / (double)sr * bpm / 60.0 * spq; }
            long st = (long)std::floor(pos);
            double frac = pos - (double)st;
            if (swung(div)) {
                const double SW = 0.62, pr = std::floor(pos * 0.5), f = pos * 0.5 - pr;
                st = 2 * (long)pr + (f >= SW ? 1 : 0);
                frac = f >= SW ? (f - SW) / (1.0 - SW) : f / SW;
            }
            if (D.toTop) { D.top = hostClock ? st : 0; D.toTop = false; }
            if (st != D.lastStep) {
                D.lastStep = st;
                if (seq) {
                    D.stepIdx = hostClock ? (int)((((st - D.top) % seqLen) + seqLen) % seqLen) : (D.stepIdx + 1) % seqLen;
                    const int i = D.stepIdx, v = P.step[i];
                    if (v == ST_REST) { if (D.playing >= 0) lineOff(D); D.playing = -1; }
                    else {
                        for (int k = 0; k < NLOCK; k++) D.lk[k] = P.lock[k][i];
                        if (v >= 0) {
                            const bool slide = P.slew[i] && D.playing >= 0 && D.gate;
                            const int nt = std::clamp(v + D.transpose, 0, 127);
                            const bool tied = !slide && D.over && D.playing >= 0 && D.gate && nt != D.playing;   /* (drawn into this one: legato) */
                            const bool bound = D.full && D.playing >= 0 && D.gate;
                            if (!slide && !tied && D.gate) lineOff(D);
                            D.playing = nt;
                            lineOn(D, P, sr, nt, (float)std::max<int>(1, P.vel[i]) / 127.0f, slide || tied, slide, slide, bound);
                        }
                    }
                } else {
                    const int note = arpNext(D, P);
                    if (note >= 0) {
                        const bool bound = D.full && D.playing >= 0 && D.gate;
                        if (D.gate) lineOff(D);
                        const int src = std::max(0, note);
                        float ve = D.hvel[src];
                        for (int o = 1; ve <= 0.0f && src - 12 * o >= 0 && o < 3; o++) ve = D.hvel[src - 12 * o];
                        D.playing = note;
                        lineOn(D, P, sr, note, ve > 0.0f ? ve : 0.8f, false, false, false, bound);
                    }
                }
            }
            const int ln = seq && D.stepIdx >= 0 ? P.len[D.stepIdx] : 0;
            const float gl = ln > 0 ? (float)ln * 0.01f : gateLen;
            D.over = ln >= LEN_OVER;
            D.full = ln == 0 && gateLen >= 0.999f;
            if (D.playing >= 0 && D.gate && frac >= (double)gl && gl < 0.999f) {
                bool on = false;
                if (seq && D.stepIdx >= 0) { const int nx = (D.stepIdx + 1) % seqLen; on = P.step[nx] == ST_TIE || (P.step[nx] >= 0 && P.slew[nx]); }
                if (!on) lineOff(D);
            }
        }
        runShow = seq;

        /* ---- the control rate */
        const float dLock = D.lk[LK_DECAY] >= 0 ? (float)D.lk[LK_DECAY] * 0.001f : -1.0f;
        const float tA = B(P_EATT), tD = B(P_EDEC), es = card.env;
        auto pos01 = [](float v, float t) { return clampf(v + t, 0.0f, 1.0f); };
        D.fe.kA = kOf(envSeconds(0, pos01(K(P_FA), tA)) * 0.6824f * es, sr);
        D.ae.kA = kOf(envSeconds(0, pos01(K(P_AA), tA)) * 0.6824f * es, sr);
        /* (the filter's decay and release fall about 4.2 times slower than the amp's at the same knob: measured) */
        D.fe.kD = kOf((envSeconds(1, pos01(dLock >= 0.0f ? dLock : K(P_FD), tD)) * 0.14476f * 4.2f + 0.05f) * es, sr);
        D.fe.kR = kOf((envSeconds(2, pos01(K(P_FR), tD)) * 0.14476f * 4.2f + 0.05f) * es, sr);
        D.ae.kD = kOf(envSeconds(1, pos01(dLock >= 0.0f ? dLock : K(P_AD), tD)) * 0.14476f * es, sr);
        D.ae.kR = kOf(envSeconds(2, pos01(K(P_AR), tD)) * 0.14476f * es, sr);
        D.fe.sus = K(P_FS);
        D.ae.sus = K(P_AS);
        /* SLOP: a slow wander of its own for each oscillator, a trace of it always there */
        if (--D.drN <= 0) { D.drN = (int)(sr / BLOCK * (1.5f + 1.25f * (1.0f + rndF(D.rng)))); D.dw1 = rndF(D.rng); D.dw2 = rndF(D.rng); }
        const float dk = 1.0f - std::exp(-(float)BLOCK / (1.2f * sr)), slop = 0.15f + 14.0f * K(P_SLOP) * K(P_SLOP);
        D.dr1 += (D.dw1 - D.dr1) * dk;
        D.dr2 += (D.dw2 - D.dr2) * dk;

        const float lhz = P.p[P_LSYNC] ? (float)(bpm / 60.0) * lfoSyncDiv(P.p[P_LFREQ], nullptr) : lfoHz(K(P_LFREQ));
        const float lInc = std::min(lhz / sr, 0.45f);
        const int lsh = P.p[P_LSHAPE];
        const bool lnoise = lsh == LS_RANDOM && P.p[P_LFREQ] >= 1000 && !P.p[P_LSYNC];   /* (Random at the very top: white noise) */
        const float tCut = D.lk[LK_CUT] >= 0 ? (float)D.lk[LK_CUT] * 0.001f : K(P_CUT), tRes = D.lk[LK_RES] >= 0 ? (float)D.lk[LK_RES] * 0.001f : K(P_RES);
        const float tSld = D.lk[LK_SLIDER] >= 0 ? (float)D.lk[LK_SLIDER] * 0.001f : K(P_SLIDER);
        const float mv = K(P_MVOL), tVol = mv * mv * 1.35f;
        const bool low = P.p[P_O2LOW] != 0, sync = P.p[P_SYNC] != 0;
        const float tM2 = low ? 0.0f : 0.5f * K(P_MIX2), nz = K(P_NOISE), tNz = 0.7f * nz * nz * noiseG;
        const float tLA = sqSign(B(P_LPAMT)) * 9.0f, tHA = sqSign(B(P_HPAMT)) * 7.0f, tPF = sqSign(B(P_PMFENV)), tPO = sqSign(B(P_PMOSC2));
        const float la = K(P_LAMT), atA = B(P_ATAMT);
        const float tVel = 0.5f * D.vel + 0.5f * D.vel * D.vel;
        struct Pair { Glide2 *g; float t; };
        const Pair prs[] = {{&D.cut, tCut}, {&D.res, tRes}, {&D.hcut, K(P_HCUT)}, {&D.hres, K(P_HRES)}, {&D.m1, 0.5f * K(P_MIX1)}, {&D.m2, tM2}, {&D.sub, 0.5f * K(P_SUB)},
                            {&D.noise, tNz}, {&D.sh1, K(P_O1SHAPE)}, {&D.sh2, K(P_O2SHAPE)}, {&D.pw1, K(P_O1PW)}, {&D.pw2, K(P_O2PW)}, {&D.lpA, tLA}, {&D.hpA, tHA},
                            {&D.pmF, tPF}, {&D.pmO, tPO}, {&D.lfoA, la * la}, {&D.sld, tSld}, {&D.vol, tVol}, {&D.amp, K(P_AAMT)}, {&D.wheel, D.mod}, {&D.bendS, D.bend},
                            {&D.press, D.at}, {&D.cc, D.cc74}};
        for (auto &q : prs) q.g->to(q.t);
        const bool lO1 = P.p[P_L_O1], lO2 = P.p[P_L_O2], lPW = P.p[P_L_PW], lLP = P.p[P_L_LP], lHP = P.p[P_L_HP], lVCA = P.p[P_L_VCA];
        const bool mO1 = P.p[P_M_O1], mSh = P.p[P_M_SHAPE], mPW = P.p[P_M_PW], mLP = P.p[P_M_LP], mHP = P.p[P_M_HP];
        const float sO1 = B(P_S_O1) * 24.0f, sO2 = B(P_S_O2) * 24.0f, sLP = B(P_S_LP) * 6.0f, sHP = B(P_S_HP) * 6.0f, sLF = B(P_S_LFO);
        const float aO1 = P.p[P_AT_O1] ? atA * 12.0f : 0.0f, aO2 = P.p[P_AT_O2] ? atA * 12.0f : 0.0f, aLP = P.p[P_AT_LP] ? atA * 5.0f : 0.0f,
                    aHP = P.p[P_AT_HP] ? atA * 5.0f : 0.0f, aVC = P.p[P_AT_VCA] ? atA : 0.0f, aLF = P.p[P_AT_LFO] ? atA : 0.0f;
        const float lkey = P.p[P_LPKEY] * 0.5f, hkey = P.p[P_HPKEY] * 0.5f;
        const float lvel = P.p[P_LPVEL] ? D.vel : 1.0f, hvel = P.p[P_HPVEL] ? D.vel : 1.0f, avel = P.p[P_AVEL] ? tVel : 0.8f;
        const float tune = B(P_MTUNE), o1s = (float)P.p[P_O1FREQ], o2s = (float)P.p[P_O2FREQ] + B(P_O2FINE) * 0.5f, br = (float)P.p[P_BENDRANGE];
        const bool o2key = P.p[P_O2KEY] != 0;
        const float velK = 1.0f - std::exp(-1.0f / (0.002f * sr));
        Wave w1, w2;

        for (int s = 0; s < m; s++) {
            const int si = at + s;
            for (auto &q : prs) q.g->run(q.t, ks);
            const float slider = D.sld.b, press = D.press.b;
            /* -- the LFO */
            D.lph += lInc;
            if (D.lph >= 1.0f) { D.lph -= 1.0f; D.lsh = rndF(D.rng); }
            switch (lsh) {                                                 /* (saws and square push one way only, as the original's) */
            case LS_REVSAW: D.lval = 1.0f - D.lph; break;
            case LS_SAW: D.lval = D.lph; break;
            case LS_SQUARE: D.lval = D.lph < 0.5f ? 1.0f : 0.0f; break;
            case LS_RANDOM: D.lval = lnoise ? rndF(D.rng) : D.lsh; break;
            default: D.lval = 1.0f - 4.0f * std::fabs(D.lph - 0.5f); break;
            }
            const float lamt = clampf(D.lfoA.b + D.wheel.b * D.wheel.b * 0.25f + slider * sLF + press * aLF, -1.0f, 1.0f), lfo = D.lval * lamt;
            /* -- the envelopes */
            const float fen = D.fe.tick(), aen = D.ae.tick();
            /* -- the pitch */
            if (D.glide > 0.0f) {
                const float to = (float)D.note, df = to - D.pitch;
                if (std::fabs(df) <= D.glide) { D.pitch = to; D.glide = 0.0f; }
                else D.pitch += df > 0.0f ? D.glide : -D.glide;
            }
            const float p = D.pitch + D.bendS.b * br + tune;
            const float pmF = D.pmF.b * fen, pmO = D.pmO.b;
            float semi2 = o2s + (0.7f * swtd_vcm_cents(&card, p) + 0.3f * swtd_vcm_cents(&card2, p) + D.dr2 * slop) * 0.01f + (lO2 ? lfo * 12.0f : 0.0f) + slider * sO2 + press * aO2 + (o2key ? p : p - D.pitch + 60.0f);
            float inc2 = low ? fexp2((semi2 - 60.0f) * (1.0f / 12.0f)) / sr : 440.0f * fexp2((semi2 - 69.0f) * (1.0f / 12.0f)) / sr;
            inc2 = clampf(inc2, 1e-7f, 0.45f);
            w2.set(D.sh2.b, D.pw2.b + (lPW ? lfo * 0.45f : 0.0f));
            bool wr1, wr2;
            float wd1 = 0.0f, wd2 = 0.0f;
            const float o2 = D.o2.tick(tab, w2, inc2, -1.0f, wr2, wd2);
            const float mod = pmF + pmO * o2;                              /* (the two sources, together to every destination) */
            const float semi1 = o1s + (swtd_vcm_cents(&card, p) + D.dr1 * slop) * 0.01f + (lO1 ? lfo * 12.0f : 0.0f) + slider * sO1 + press * aO1 + p
                              + (mO1 ? (pmF * 3.0f + pmO * o2 * 2.0f) * 12.0f : 0.0f);
            const float inc1 = clampf(440.0f * fexp2((semi1 - 69.0f) * (1.0f / 12.0f)) / sr, 1e-7f, 0.45f);
            w1.set(D.sh1.b + (mSh ? mod : 0.0f), D.pw1.b + (lPW ? lfo * 0.45f : 0.0f) + (mPW ? mod * 0.45f : 0.0f));
            const float o1 = D.o1.tick(tab, w1, inc1, sync && wr2 ? wd2 : -1.0f, wr1, wd1);
            if (wr1) D.flip = 1.0f - D.flip;
            D.subd[D.subw & 15] = 1.0f - 4.0f * std::fabs((D.o1.ph + D.flip) * 0.5f - 0.5f);
            const float sub = D.subd[(D.subw - (BL_H)) & 15];
            D.subw++;
            /* (a transistor core's edges are not a computer's: the top falls off gently from 8.5 kHz, the fundamental stands on
               more) */
            const float osc = D.m1.b * o1 + D.m2.b * o2 + D.sub.b * sub;
            D.topS = flushDn(D.topS + (osc - D.topS) * topK);
            D.bodyS = flushDn(D.bodyS + (D.topS - D.bodyS) * bodyK);
            float x = D.topS + 0.28f * D.bodyS + D.noise.b * rndF(D.rng);
            /* -- the low-pass (first, as on the original) */
            float cut = 4.321928f + D.cut.b * 9.965784f + card.cutoff + (D.cc.b - 0.5f) * 8.0f + D.lpA.b * fen * lvel + lkey * (p - 60.0f) * (1.0f / 12.0f)
                      + (lLP ? lfo * 4.0f : 0.0f) + slider * sLP + press * aLP;
            if (mLP) cut += pmF * 7.0f + pmO * o2 * 5.0f;
            const float ra = D.res.b, rt = clampf((ra - 0.85f) * (1.0f / 0.15f), 0.0f, 1.0f);
            float kr = (4.25f * ra * (0.6f + 0.4f * ra) + 1.2f * rt * rt) * (1.0f + 2.0f * card.reso);
            {   /* (the resonance gives out towards the very top, as an analogue filter's, and at the very bottom) */
                float t = clampf((cut - 13.29f) * (1.0f / 0.81f), 0.0f, 1.0f);
                kr *= 1.0f - 0.4f * t * (2.0f - t);
                t = clampf((cut - 4.64f) * (1.0f / 1.26f), 0.0f, 1.0f);
                kr *= 0.55f + 0.45f * t * (2.0f - t);
            }
            const float comp = 1.0f + kr * 0.55f;                          /* (most of the bass the resonance takes, back) */
            if (kr > 3.7f) {                                               /* (self-oscillating: in tune) */
                const float hz = minf(fexp2(cut), 17500.0f);
                cut += (0.0135f + 1.26e-6f * hz) * clampf((kr - 3.7f) * (1.0f / 0.55f), 0.0f, 1.0f) + (0.023f + 2.35e-6f * hz) * clampf(kr - 4.25f, 0.0f, 1.3f);
            }
            const float g = tanR(wLp * clampf(fexp2(cut), 12.0f, 17500.0f)), ig = 1.0f / (1.0f + g), G = g * ig, G4 = 1.0f / (1.0f + kr * G * G * G * G);
            float y;
            if (os2) {
                float e0, e1;
                D.hb.up(x, e0, e1);
                e0 = D.lp.run(hot(e0), G, ig, G4, kr);
                e1 = D.lp.run(hot(e1), G, ig, G4, kr);
                y = D.hb.down(e0, e1);
            } else
                y = D.lp.run(hot(x), G, ig, G4, kr);
            y *= comp;
            /* -- the high-pass: 12 dB, resonant (at its bottom it is out of the way) */
            float hp = 3.3219f + D.hcut.b * 9.2288f + D.hpA.b * fen * hvel + hkey * (p - 60.0f) * (1.0f / 12.0f) + (lHP ? lfo * 3.0f : 0.0f) + slider * sHP + press * aHP;
            if (mHP) hp += pmF * 5.0f + pmO * o2 * 4.0f;
            const float hon = clampf((hp - 4.2f) * 2.5f, 0.0f, 1.0f);
            {
                const float kh = 2.0f - 1.85f * D.hres.b, g = tanR(PI / sr * clampf(fexp2(hp), 8.0f, 12000.0f)), a1 = 1.0f / (1.0f + g * (g + kh));
                const float v3 = y - D.h2, v1 = a1 * D.h1 + g * a1 * v3, v2 = D.h2 + g * v1;
                D.h1 = flushDn(2.0f * v1 - D.h1);
                D.h2 = flushDn(2.0f * v2 - D.h2);
                y += (-kh * v1 - v2) * hon;
            }
            /* -- the VCA */
            D.velSm += (avel - D.velSm) * velK;
            const float lu = lsh == LS_TRI || lsh == LS_RANDOM ? 0.5f + 0.5f * D.lval : D.lval, trem = lVCA ? 1.0f - std::fabs(lamt) * (lamt < 0.0f ? lu : 1.0f - lu) : 1.0f;
            y = softT(y * 0.8f) * 1.25f;                                   /* (the VCA rounds its peaks off) */
            const float o = y * aen * D.amp.b * D.velSm * trem * maxf(0.0f, 1.0f + press * aVC) * card.level * 0.9f;
            L[si] = R[si] = o * 1.15f;
        }
        D.lp.flush();
        D.hb.flush();
        /* ---- the effects, the console, the volume, the output stage */
        Fx::Set fs;
        fs.on = P.p[P_FXON] != 0;
        fs.fx1 = P.p[P_FX1];
        fs.fx2 = P.p[P_FX2];
        fs.mix1 = clampf(K(P_FX1MIX) + D.sld.b * B(P_S_FX1), 0.0f, 1.0f);
        fs.mix2 = clampf(K(P_FX2MIX) + D.sld.b * B(P_S_FX2), 0.0f, 1.0f);
        fs.a1 = K(P_FX1P1);
        fs.b1 = K(P_FX1P2);
        fs.a2 = K(P_FX2P1);
        fs.b2 = K(P_FX2P2);
        fs.bbdSec = P.p[P_FX1SYNC] ? bbdSyncQuarters(P.p[P_FX1P1], nullptr) * 60.0f / (float)bpm : 0.02f * std::pow(50.0f, fs.a1);
        fs.note = D.pitch;
        D.fx.process(L + at, R + at, m, fs);
        if (finishOn) {
            D.finish.setContext(D.gate ? 1 : 0, D.note);
            D.finish.process(L + at, R + at, m);
        }
        for (int s = 0; s < m; s++) {
            float l = L[at + s] * D.vol.b, r = R[at + s] * D.vol.b;
            if (!D.out.run(l, r)) { panic(); l = r = 0.0f; }
            L[at + s] = l;
            R[at + s] = r;
            peakOut = maxf(peakOut, maxf(std::fabs(l), std::fabs(r)));
        }
    }
    D.quiet = peakOut > 1e-5f || D.gate || D.ae.st != Env::IDLE ? 0 : std::min(1 << 28, D.quiet + n);
    envShow = D.ae.v;
    lfoShow = P.p[P_LSHAPE] == LS_TRI || P.p[P_LSHAPE] == LS_RANDOM ? 0.5f + 0.5f * D.lval : D.lval;
    gateShow = D.gate;
    waitShow = D.wait;
    recShow = D.rec;
    stepShow = D.rec ? D.recPos % NSTEP : (runShow ? D.stepIdx : -1);
}
} // namespace ar5
