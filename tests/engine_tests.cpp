/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
/* AR5CH's engine alone (no JUCE). Run: build-tests/engine_tests (exit 1 on a failure); with a folder as argument it
 * writes each program and effect as a WAV there. */
#include "Engine.h"
#include "Presets.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
using namespace ar5;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); fails++; } } while (0)
static float SR = 48000.0f;
struct Run { std::vector<float> L, R; float peak = 0; bool finite = true; };
static Run play(Engine &e, float sec, int block = 256)
{
    Run r;
    const int n = (int)(sec * SR);
    r.L.resize((size_t)n);
    r.R.resize((size_t)n);
    for (int at = 0; at < n; at += block) e.render(r.L.data() + at, r.R.data() + at, std::min(block, n - at));
    for (int i = 0; i < n; i++) {
        const float a = r.L[(size_t)i], b = r.R[(size_t)i];
        if (!std::isfinite(a) || !std::isfinite(b)) r.finite = false;
        r.peak = std::max({r.peak, std::fabs(a), std::fabs(b)});
    }
    return r;
}
static float rms(const std::vector<float> &x, float a, float b)
{
    double s = 0;
    const size_t i0 = (size_t)(a * SR), i1 = std::min(x.size(), (size_t)(b * SR));
    for (size_t i = i0; i < i1; i++) s += (double)x[i] * x[i];
    return (float)std::sqrt(s / (double)std::max<size_t>(1, i1 - i0));
}
static float db(float x) { return 20.0f * std::log10(std::max(1e-9f, x)); }
static std::vector<double> spectrum(const std::vector<float> &x, size_t st, int N)
{
    std::vector<std::complex<double>> a((size_t)N);
    for (int i = 0; i < N; i++) {
        const double w = 2.0 * M_PI * i / N;
        a[(size_t)i] = x[st + (size_t)i] * (0.35875 - 0.48829 * std::cos(w) + 0.14128 * std::cos(2 * w) - 0.01168 * std::cos(3 * w));
    }
    for (int i = 1, j = 0; i < N; i++) { int b = N >> 1; for (; j & b; b >>= 1) j ^= b; j |= b; if (i < j) std::swap(a[(size_t)i], a[(size_t)j]); }
    for (int len = 2; len <= N; len <<= 1) {
        const std::complex<double> wl = std::polar(1.0, -2 * M_PI / len);
        for (int i = 0; i < N; i += len) { std::complex<double> w(1); for (int j = 0; j < len / 2; j++) { auto u = a[(size_t)(i + j)], v = a[(size_t)(i + j + len / 2)] * w; a[(size_t)(i + j)] = u + v; a[(size_t)(i + j + len / 2)] = u - v; w *= wl; } }
    }
    std::vector<double> m((size_t)N / 2);
    for (int i = 0; i < N / 2; i++) m[(size_t)i] = std::abs(a[(size_t)i]);
    return m;
}
/* the fundamental: the strongest peak under lim, refined between the bins */
static float pitchHz(const std::vector<float> &x, float at, float lim = 5000.0f)
{
    const int N = 32768;
    auto m = spectrum(x, (size_t)(at * SR), N);
    int k = 3;
    for (int i = 3; i < (int)(lim * N / SR); i++) if (m[(size_t)i] > m[(size_t)k]) k = i;
    const double a = std::log(m[(size_t)k - 1] + 1e-12), b = std::log(m[(size_t)k] + 1e-12), c = std::log(m[(size_t)k + 1] + 1e-12);
    return (float)((k + 0.5 * (a - c) / (a - 2 * b + c)) * SR / N);
}
static float cents(float a, float b) { return 1200.0f * std::log2(a / b); }
static Program open()
{
    Program p = FACTORY[0];
    p.p[P_CUT] = 1000; p.p[P_RES] = 0; p.p[P_LPAMT] = 0; p.p[P_AS] = 1000; p.p[P_SLOP] = 0; p.p[P_LPKEY] = 0; p.p[P_AVEL] = 0; p.p[P_S_LP] = 0;
    return p;
}
static Engine &fresh(Engine &e, const Program &p) { e.prepare(SR); e.setProgram(p); e.setVcm(0); e.setFinish(false); return e; }
static void wav(const std::string &f, const Run &r)
{
    FILE *o = std::fopen(f.c_str(), "wb");
    if (!o) return;
    const uint32_t n = (uint32_t)r.L.size() * 4, sr = (uint32_t)SR, br = sr * 4, x36 = 36 + n, s16 = 16;
    const uint16_t one = 1, two = 2, four = 4, b16 = 16;
    std::fwrite("RIFF", 1, 4, o); std::fwrite(&x36, 4, 1, o); std::fwrite("WAVEfmt ", 1, 8, o); std::fwrite(&s16, 4, 1, o);
    std::fwrite(&one, 2, 1, o); std::fwrite(&two, 2, 1, o); std::fwrite(&sr, 4, 1, o); std::fwrite(&br, 4, 1, o); std::fwrite(&four, 2, 1, o); std::fwrite(&b16, 2, 1, o);
    std::fwrite("data", 1, 4, o); std::fwrite(&n, 4, 1, o);
    for (size_t i = 0; i < r.L.size(); i++) { int16_t v[2] = {(int16_t)std::lround(r.L[i] * 32000), (int16_t)std::lround(r.R[i] * 32000)}; std::fwrite(v, 2, 2, o); }
    std::fclose(o);
}

int main(int argc, char **argv)
{
    static Engine e;
    /* 1: in tune, every rate; the sub an octave down */
    for (float s : {44100.0f, 48000.0f, 96000.0f}) {
        SR = s;
        for (int n : {36, 48, 60, 72, 84}) {
            fresh(e, open()).noteOn(1, n, 0.8f);
            const float hz = pitchHz(play(e, 1.5f).L, 0.3f), want = 440.0f * std::exp2((float)(n - 69) / 12.0f);
            CHECK(std::fabs(cents(hz, want)) < 3.0f, "note %d at %.0f: %.2f Hz, wanted %.2f", n, (double)s, (double)hz, (double)want);
        }
        Program p = open();
        p.p[P_MIX1] = 0; p.p[P_SUB] = 1000;
        fresh(e, p).noteOn(1, 60, 0.8f);
        const float hz = pitchHz(play(e, 1.5f).L, 0.3f);
        CHECK(std::fabs(cents(hz, 130.81f)) < 3.0f, "sub at %.0f: %.2f Hz", (double)s, (double)hz);
    }
    SR = 48000.0f;
    /* 2: aliasing: saw and narrow pulse at a high note, nothing off the harmonics above -60 dB */
    for (int sh : {0, 500, 1000}) for (int sync : {0, 1}) {
        Program p = open();
        p.p[P_O1SHAPE] = (int16_t)sh; p.p[P_O1PW] = 300; p.p[P_SYNC] = (int16_t)sync; p.p[P_O2FINE] = 0; p.p[P_O1FREQ] = (int16_t)(sync ? 7 : 0); p.p[P_MIX1] = 250;
        fresh(e, p).noteOn(1, 93, 0.8f);
        auto r = play(e, 1.5f);
        const int N = 32768;
        auto m = spectrum(r.L, (size_t)(0.5f * SR), N);
        const double f0 = 1760.0;
        double top = 0, off = 0;
        for (int i = 8; i < (int)(18000.0 * N / SR); i++) {
            const double f = i * (double)SR / N, d = std::fabs(f - f0 * std::round(f / f0));
            if (d < 12.0 && f > 100) top = std::max(top, m[(size_t)i]); else if (d > 60.0) off = std::max(off, m[(size_t)i]);
        }
        const double al = 20 * std::log10(off / top);
        std::printf("aliasing shape %d sync %d: %.1f dB\n", sh, sync, al);
        CHECK(al < -60.0, "aliasing %.1f dB (shape %d, sync %d)", al, sh, sync);
    }
    /* 3: the filter sings in tune, at a steady level */
    for (int n : {48, 60, 72}) {
        Program p = open();
        p.p[P_MIX1] = 0; p.p[P_NOISE] = 40; p.p[P_RES] = 1000; p.p[P_LPKEY] = KA_FULL;
        p.p[P_CUT] = (int16_t)std::lround((std::log2(261.63) - 4.321928) / 9.965784 * 1000.0);
        fresh(e, p).noteOn(1, n, 0.8f);
        auto r = play(e, 2.0f);
        const float hz = pitchHz(r.L, 0.8f), want = 440.0f * std::exp2((float)(n - 69) / 12.0f);
        std::printf("self-oscillation %d: %.1f Hz (%.0f cents), %.1f dB\n", n, (double)hz, (double)cents(hz, want), (double)db(rms(r.L, 1, 2)));
        CHECK(std::fabs(cents(hz, want)) < 40.0f && rms(r.L, 1, 2) > 0.03f, "self-oscillation at %d: %.1f Hz", n, (double)hz);
    }
    /* 4: envelopes as long as they say: a release at full still sounds a second later; the attack takes its time */
    {
        Program p = open();
        p.p[P_AR] = 1000;
        fresh(e, p).noteOn(1, 48, 0.8f);
        play(e, 0.5f);
        e.noteOff(1, 48);
        auto r = play(e, 3.0f);
        CHECK(rms(r.L, 1.0f, 1.1f) > 0.3f * rms(r.L, 0.0f, 0.1f), "the longest release is gone after a second");
        p = open();
        p.p[P_AA] = 1000;
        fresh(e, p).noteOn(1, 48, 0.8f);
        r = play(e, 6.0f);
        CHECK(rms(r.L, 0.4f, 0.5f) < 0.5f * rms(r.L, 5.4f, 5.6f), "the longest attack is over at once");
        p = open();
        p.p[P_EATT] = 500;                                             /* (the panel's ATTACK on its own does the same) */
        fresh(e, p).noteOn(1, 48, 0.8f);
        r = play(e, 6.0f);
        CHECK(rms(r.L, 0.4f, 0.5f) < 0.5f * rms(r.L, 5.4f, 5.6f), "the panel's ATTACK does nothing");
    }
    /* 5: velocity, the slider, aftertouch, CC 74 move the sound; CC 74 back in the middle leaves the knob alone */
    {
        auto level = [&](std::function<void(Program &)> set, std::function<void(Engine &)> act, float vel = 0.8f) {
            Program p = FACTORY[0];
            p.p[P_SLOP] = 0;
            set(p);
            fresh(e, p);
            act(e);
            e.noteOn(1, 48, vel);
            auto r = play(e, 1.0f);
            auto m = spectrum(r.L, (size_t)(0.3f * SR), 16384);
            double s = 0;
            for (int i = 1000; i < 6000; i++) s += m[(size_t)i] * m[(size_t)i];
            return (float)std::sqrt(s);
        };
        auto none = [](Program &p) { p.p[P_CUT] = 400; };
        const float ref = level(none, [](Engine &) {});
        CHECK(level([](Program &p) { p.p[P_CUT] = 400; p.p[P_SLIDER] = 1000; }, [](Engine &) {}) > 3.0f * ref, "the slider does not open the filter");
        CHECK(level(none, [](Engine &x) { x.pressure(1, 1.0f); }) > 1.5f * ref, "aftertouch does not open the filter");
        CHECK(level(none, [](Engine &x) { x.cutoffCC(1, 1.0f); }) > 3.0f * ref, "CC 74 does nothing");
        CHECK(std::fabs(level(none, [](Engine &x) { x.cutoffCC(1, 1.0f); x.cutoffCC(1, 0.5f); }) / ref - 1.0f) < 0.05f, "CC 74 holds the cutoff");
        CHECK(level(none, [](Engine &) {}, 0.3f) < 0.6f * ref, "no velocity");
    }
    /* 6: every program: no sound by itself, finite, under -3 dBFS, no note left hanging */
    for (int i = 0; i < NFACTORY; i++) {
        e.prepare(SR); e.setProgram(FACTORY[i]); e.setVcm(0.5f); e.setFinish(true);
        CHECK(play(e, 1.0f).peak < 1e-6f, "%s sounds by itself", FACTORY[i].name);
        e.noteOn(1, 48, 0.9f);
        auto r = play(e, 2.0f);
        std::printf("%-20s peak %.1f dB, rms %.1f dB\n", FACTORY[i].name, (double)db(r.peak), (double)db(rms(r.L, 0, 2)));
        CHECK(r.finite && r.peak > 0.08f && r.peak <= 0.7085f, "%s: peak %.3f", FACTORY[i].name, (double)r.peak);
        e.noteOff(1, 48);
        play(e, 14.0f);
        CHECK(play(e, 1.0f).peak < 1e-4f, "%s hangs", FACTORY[i].name);
        if (argc > 1) {
            e.prepare(SR); e.setProgram(FACTORY[i]);
            if (i == 3) { e.host(false, 0, 128); e.button(Engine::B_PLAY); wav(std::string(argv[1]) + "/3.wav", play(e, 8.0f)); }
            else {
                Run all;
                const int notes[] = {36, 36, 48, 39, 41, 36, 34, 46};
                for (int n : notes) { const int k = n + (i == 2 ? 24 : 0); e.noteOn(1, k, 0.9f); auto a = play(e, 0.45f); e.noteOff(1, k); auto b = play(e, 0.1f); for (auto *q : {&a, &b}) { all.L.insert(all.L.end(), q->L.begin(), q->L.end()); all.R.insert(all.R.end(), q->R.begin(), q->R.end()); } }
                auto t = play(e, 1.5f);
                all.L.insert(all.L.end(), t.L.begin(), t.L.end()); all.R.insert(all.R.end(), t.R.begin(), t.R.end());
                wav(std::string(argv[1]) + "/" + std::to_string(i) + ".wav", all);
            }
        }
    }
    /* 7: the effects: each heard, about as loud as without, silent afterwards, off is off to the bit */
    {
        Program p = open();
        p.p[P_CUT] = 650;
        p.p[P_FXON] = 0;
        fresh(e, p).noteOn(1, 48, 0.8f);
        const auto dry = play(e, 2.0f);
        for (int t = 1; t < NFX1 + NFX2 - 1; t++) {
            Program q = p;
            q.p[P_FXON] = 1;
            const bool one = t < NFX1;
            q.p[one ? P_FX1 : P_FX2] = (int16_t)(one ? t : t - NFX1 + 1);
            q.p[P_FX1MIX] = 500; q.p[P_FX1SYNC] = 0; q.p[P_FX1P1] = 450;
            for (int d : {0, 500, 1000}) {
                if (one && t != F1_DIST && d != 500) continue;
                if (t == F1_DIST) { q.p[P_FX1P1] = (int16_t)d; q.p[P_FX1MIX] = 1000; }
                if (!one) q.p[P_FX2MIX] = (int16_t)d;
                fresh(e, q).noteOn(1, 48, 0.8f);
                auto r = play(e, 2.0f);
                double df = 0;
                for (size_t i = 0; i < r.L.size(); i++) df = std::max(df, (double)std::fabs(r.L[i] - dry.L[i]));
                const float g = db(rms(r.L, 0.5f, 2)) - db(rms(dry.L, 0.5f, 2));
                std::printf("fx %-12s %4d: %+.1f dB\n", one ? FX1_NAME[t] : FX2_NAME[t - NFX1 + 1], d, (double)g);
                CHECK(r.finite && r.peak <= 0.7085f && std::fabs(g) < 7.0f, "effect %d: %+.1f dB, peak %.2f", t, (double)g, (double)r.peak);
                if (one || d > 0) CHECK(df > 0.01, "effect %d is not heard", t);
            }
            q.p[P_FXON] = 0;
            fresh(e, q).noteOn(1, 48, 0.8f);
            auto r = play(e, 2.0f);
            float df = 0;
            for (size_t i = 0; i < r.L.size(); i++) df = std::max({df, std::fabs(r.L[i] - dry.L[i]), std::fabs(r.R[i] - dry.R[i])});
            CHECK(df < 1e-6f, "EFFECTS off is no bypass (%d: %.6f)", t, (double)df);
        }
        p.p[P_FXON] = 1; p.p[P_FX1] = F1_BBD; p.p[P_FX1P2] = 1000; p.p[P_FX1MIX] = 1000;   /* (the delay feeding itself stays tame) */
        fresh(e, p).noteOn(1, 48, 1.0f);
        auto r = play(e, 20.0f);
        CHECK(r.finite && r.peak <= 0.7085f, "the delay runs away: %.2f", (double)r.peak);
    }
    /* 8: the sequence: keeps time, rests are silent, ties and slews run on, locks do, it stops cleanly, transposes */
    {
        Program p = open();
        for (int i = 0; i < NSTEP; i++) p.step[i] = ST_REST;
        p.p[P_SEQLEN] = 8; p.p[P_AR] = 0; p.p[P_GATELEN] = 500; p.p[P_DIV] = TD_8;
        p.step[0] = 48; p.step[2] = 60; p.step[3] = ST_TIE; p.step[5] = 48; p.step[6] = 60; p.slew[6] = 1;
        fresh(e, p);
        e.host(false, 0, 120);
        e.button(Engine::B_PLAY);
        auto r = play(e, 2.0f);                                          /* (an eighth: 0.25 s) */
        auto lv = [&](float a) { return rms(r.L, a, a + 0.02f); };
        CHECK(lv(0.06f) > 0.05f && lv(0.24f) < 0.02f && lv(0.4f) < 0.01f, "step 1 or the rest after it");
        CHECK(lv(0.56f) > 0.05f && lv(0.73f) > 0.05f && lv(0.8f) > 0.05f && lv(1.1f) < 0.01f, "the tie");
        CHECK(lv(1.3f) > 0.05f && lv(1.47f) > 0.05f && lv(1.55f) > 0.05f && lv(1.9f) < 0.01f, "the slew");
        e.button(Engine::B_PLAY);
        play(e, 1.0f);
        CHECK(play(e, 0.5f).peak < 1e-3f && e.lineNote() < 0, "the sequence leaves a note");
        e.button(Engine::B_PLAY);
        e.noteOn(1, 67, 0.8f);
        play(e, 0.05f);
        CHECK(e.lineNote() == 55, "a key does not transpose (%d)", e.lineNote());
        e.noteOff(1, 67);
        e.button(Engine::B_PLAY);
        play(e, 0.3f);
        CHECK(e.lineNote() < 0, "a key let go while it ran hangs");
        /* the lock */
        for (int i = 0; i < 8; i++) p.step[i] = 48;
        p.p[P_CUT] = 300;
        p.lock[LK_CUT][4] = 900;
        fresh(e, p).button(Engine::B_PLAY);
        r = play(e, 2.0f);
        CHECK(rms(r.L, 1.02f, 1.1f) > 1.3f * rms(r.L, 0.02f, 0.1f) && rms(r.L, 1.27f, 1.35f) < 1.15f * rms(r.L, 0.27f, 0.35f), "the cutoff lock");
        /* started by the host, by a key */
        p.p[P_SEQSTART] = SS_HOST;
        fresh(e, p);
        CHECK(play(e, 0.5f).peak < 1e-6f, "HOST: plays alone");
        e.host(true, 4.0, 120);
        CHECK(play(e, 0.2f).peak > 0.05f, "HOST: does not start");
        e.host(false, 4.4, 120);
        play(e, 0.5f);
        CHECK(e.lineNote() < 0, "HOST: does not stop");
        p.p[P_SEQSTART] = SS_KEY;
        fresh(e, p).noteOn(1, 60, 0.8f);
        CHECK(play(e, 0.2f).peak > 0.05f, "KEY: does not start");
        e.noteOff(1, 60);
        play(e, 0.5f);
        CHECK(e.lineNote() < 0, "KEY: does not stop");
        /* PLAY's sequence and the host's transport: STOP silences it at once, START brings it back, PLAY takes it away */
        p.p[P_SEQSTART] = SS_PLAY; p.p[P_CUT] = 1000; p.p[P_GATELEN] = 1000; p.p[P_AR] = 0;
        fresh(e, p);
        double q = 0;
        auto roll = [&](float sec) { float pk = 0; for (int i = 0; i < (int)(sec * SR / 256); i++) { e.host(true, q, 120); pk = std::max(pk, play(e, 256 / SR).peak); q += 256 / SR * 2; } return pk; };
        e.button(Engine::B_PLAY); play(e, 0.3f); roll(0.6f);
        CHECK(e.seqRunning(), "PLAY, then the host: it does not run on");
        e.noteOn(1, 60, 0.8f); roll(0.1f);
        e.host(false, q, 120); play(e, 0.03f);
        CHECK(!e.seqRunning() && e.seqWaiting() && e.lineNote() < 0, "the host stops, the sequence plays on");
        e.noteOff(1, 60);
        { play(e, 0.15f); const float s1 = play(e, 0.35f).peak, s2 = play(e, 1.0f).peak; CHECK(s1 < 0.02f && s2 < 1e-3f, "sound after the host stops: %.4f, %.4f, note %d", (double)s1, (double)s2, e.lineNote()); }
        CHECK(roll(0.3f) > 0.05f && e.seqRunning(), "the host starts again, the sequence does not");
        e.button(Engine::B_PLAY); roll(0.1f); e.host(false, q, 120); play(e, 0.1f); roll(0.3f);
        CHECK(!e.seqRunning(), "PLAY off, and it comes back with the host");
        {                                                                /* (RESTART while the host runs: step 1, now) */
            Program h = open(); for (int i = 0; i < 16; i++) h.step[i] = (int8_t)(40 + i);
            h.p[P_DIV] = TD_16; h.p[P_SEQLEN] = 16; h.p[P_GATELEN] = 900;
            fresh(e, h); e.button(Engine::B_PLAY); q = 5.3; roll(0.06f);
            const int was = e.stepShown(); e.button(Engine::B_RESTART); roll(0.02f);
            CHECK(was == 5 && e.stepShown() == 0, "RESTART under the host: step %d, then %d", was, e.stepShown());
            e.host(false, q, 120); play(e, 0.1f); q = 4.55; roll(0.02f);
            CHECK(e.stepShown() == 2, "the next start is in the host's bar again: %d", e.stepShown());
        }
        for (int arp = 0; arp < 2; arp++) {                              /* (HOLD: a chord in the arpeggio, a held note) */
            Program h = open(); h.p[P_HOLD] = 1; h.p[P_ARP] = (int16_t)arp; h.p[P_AR] = 0;
            fresh(e, h); roll(0.05f); e.noteOn(1, 48, 0.8f); roll(0.2f); e.noteOff(1, 48);
            CHECK(roll(0.4f) > 0.05f, "HOLD does not hold (arp %d)", arp);
            e.host(false, q, 120); play(e, 0.3f);
            CHECK(play(e, 0.5f).peak < 1e-3f, "HOLD drones on after the host's stop (arp %d)", arp);
        }
        /* GLIDE in the sequence: a note drawn into the next slides, a short one does not; GATE LENGTH at its end slides too */
        for (int mode = 0; mode < NGLIDEMODE; mode++)
            for (int k = 0; k < 4; k++) {                                /* (k: 0 short, 1 drawn into the next, 2 GATE full, 3 drawn, GLIDE off) */
                Program h = open();
                for (int i = 0; i < NSTEP; i++) h.step[i] = ST_REST;
                h.step[0] = 48; h.step[1] = 72; h.p[P_SEQLEN] = 4; h.p[P_DIV] = TD_4; h.p[P_GLON] = k < 3; h.p[P_GLMODE] = (int16_t)mode;
                h.p[P_GLIDE] = 640; h.p[P_GATELEN] = k == 2 ? 1000 : 500; h.len[0] = k == 1 || k == 3 ? LEN_OVER : 0; h.len[1] = 100;
                fresh(e, h); e.host(false, 0, 120); e.button(Engine::B_PLAY);
                auto g = play(e, 1.0f);
                int up = 0;                                              /* the rate just after step 2: crossings in its first 60 ms */
                for (int i = (int)(0.505f * SR); i < (int)(0.565f * SR); i++) up += g.L[(size_t)i] <= 0 && g.L[(size_t)i + 1] > 0;
                const bool slid = up < 24, want = k == 1 || k == 2 || (k == 0 && mode < GM_FXRTA);   /* (523 Hz: 31; on its way up: fewer) */
                CHECK(slid == want, "glide in the sequence, mode %d, case %d: %d crossings", mode, k, up);
                CHECK((rms(g.L, 0.40f, 0.49f) > 0.05f) == (k != 0), "the step's length, case %d", k);
            }
        /* recording */
        fresh(e, open()).button(Engine::B_REC);
        e.noteOn(1, 50, 0.7f); play(e, 0.05f); e.noteOff(1, 50);
        e.button(Engine::B_REST); e.noteOn(1, 53, 0.7f); e.noteOff(1, 53); e.button(Engine::B_SLEW); e.button(Engine::B_TIE);
        e.button(Engine::B_REC);
        const auto &g = e.program();
        CHECK(g.step[0] == 50 && g.step[1] == ST_REST && g.step[2] == 53 && g.slew[2] == 1 && g.step[3] == ST_TIE && g.p[P_SEQLEN] == 4, "the recording");
    }
    /* 9: the arpeggio: its order, HOLD, no hanging note */
    {
        auto seqOf = [&](int mode, int oct) {
            Program p = open();
            p.p[P_ARP] = 1; p.p[P_ARPMODE] = (int16_t)mode; p.p[P_ARPOCT] = (int16_t)oct; p.p[P_DIV] = TD_16;
            fresh(e, p);
            e.host(false, 0, 120);
            for (int n : {55, 48, 52}) e.noteOn(1, n, 0.8f);
            std::string s;
            for (int i = 0; i < 6; i++) { play(e, 0.03f); s += std::to_string(e.lineNote()) + " "; play(e, 0.095f); }
            for (int n : {55, 48, 52}) e.noteOff(1, n);
            play(e, 0.3f);
            CHECK(e.lineNote() < 0, "the arpeggio leaves a note (mode %d)", mode);
            return s;
        };
        CHECK(seqOf(AM_UP, 1) == "48 52 55 48 52 55 ", "UP");
        CHECK(seqOf(AM_DOWN, 1) == "55 52 48 55 52 48 ", "DOWN");
        CHECK(seqOf(AM_UPDOWN, 1) == "48 52 55 52 48 52 ", "UP DOWN");
        CHECK(seqOf(AM_ASSIGN, 2) == "55 48 52 67 60 64 ", "ASSIGN, two octaves");
        Program p = open();
        p.p[P_ARP] = 1; p.p[P_HOLD] = 1;
        fresh(e, p);
        for (int n : {48, 55}) e.noteOn(1, n, 0.8f);
        for (int n : {48, 55}) e.noteOff(1, n);
        CHECK(play(e, 1.0f).peak > 0.05f, "HOLD does not hold");
        e.setParam(P_HOLD, 0);
        play(e, 0.4f);
        CHECK(e.lineNote() < 0, "HOLD off: the arpeggio runs on");
    }
    /* 10: key priority, HOLD on the keys, glide */
    {
        auto lead = [&](int km, int a, int b) { Program p = open(); p.p[P_KEYMODE] = (int16_t)km; fresh(e, p).noteOn(1, a, 0.8f); e.noteOn(1, b, 0.8f); const int x = e.lineNote(); e.noteOff(1, b); return x * 1000 + e.lineNote(); };
        CHECK(lead(KM_LAST, 60, 50) == 50060 && lead(KM_LAST, 50, 60) == 60050, "LAST");
        CHECK(lead(KM_LOW, 50, 60) == 50050 && lead(KM_LOW, 60, 50) == 50060, "LOW");
        CHECK(lead(KM_HIGHR, 60, 50) == 60060 && lead(KM_HIGHR, 50, 60) == 60050, "HIGH");
        Program p = open();
        p.p[P_HOLD] = 1;
        fresh(e, p).noteOn(1, 48, 0.8f); e.noteOff(1, 48);
        CHECK(e.lineNote() == 48, "HOLD: the key is lost");
        e.setParam(P_HOLD, 0);
        CHECK(e.lineNote() < 0, "HOLD off: the note hangs");
        p = open();
        p.p[P_GLON] = 1; p.p[P_GLMODE] = GM_FXTIME; p.p[P_GLIDE] = 900;
        fresh(e, p).noteOn(1, 36, 0.8f);
        play(e, 3.0f); e.noteOff(1, 36); e.noteOn(1, 60, 0.8f);   /* (it glides to the first note too) */
        auto r = play(e, 4.0f);
        std::printf("glide %.1f -> %.1f Hz\n", (double)pitchHz(r.L, 0.0f, 400.0f), (double)pitchHz(r.L, 3.0f));
        CHECK(pitchHz(r.L, 0.0f, 400.0f) < 120.0f && std::fabs(cents(pitchHz(r.L, 3.0f), 261.63f)) < 4.0f, "glide");
        for (int s = 0; s < NSCALE; s++) for (int k = 1; k < 8; k++) CHECK(scaleNote(s, k) > scaleNote(s, k - 1), "scale %d is not rising", s);
    }
    /* 11: any patch, any switch, the worst weather: finite, never over -3 dBFS */
    {
        uint32_t rs = 7;
        float worst = 0;
        for (int t = 0; t < 220; t++) {
            Program p = FACTORY[0];
            for (int i = 0; i < NPARAM; i++) if (i != P_SEQSTART) p.p[i] = (int16_t)(PARAMS[i].lo + (int)(rndU(rs) % (uint32_t)(PARAMS[i].hi - PARAMS[i].lo + 1)));
            p.p[P_MVOL] = 1000;
            SR = t % 3 == 0 ? 44100.0f : t % 3 == 1 ? 48000.0f : 96000.0f;
            e.prepare(SR); e.setProgram(p); e.setFinish(t & 1); e.setVcm(1);
            e.noteOn(1, 24 + (int)(rndU(rs) % 84), 1); e.modWheel(1, 1); e.pressure(1, 1); e.bend(1, 1);
            if (t % 4 == 0) e.button(Engine::B_PLAY);
            auto r = play(e, 0.3f, 1 + (int)(rndU(rs) % 700));
            for (int k = 0; k < 6; k++) { const int q = (int)(rndU(rs) % NPARAM); e.setParam(q, (rndU(rs) & 1) ? PARAMS[q].lo : PARAMS[q].hi); }
            auto r2 = play(e, 0.3f);
            worst = std::max({worst, r.peak, r2.peak});
            CHECK(r.finite && r2.finite && std::max(r.peak, r2.peak) <= 0.7085f, "random patch %d: peak %.3f", t, (double)std::max(r.peak, r2.peak));
        }
        std::printf("220 random patches: worst peak %.1f dB\n", (double)db(worst));
        SR = 48000.0f;
    }
    /* 12: the same sound whatever the host's block size */
    {
        fresh(e, FACTORY[1]).noteOn(1, 40, 0.8f);
        auto a = play(e, 0.5f, 512);
        static Engine e2;
        fresh(e2, FACTORY[1]).noteOn(1, 40, 0.8f);
        auto b = play(e2, 0.5f, 64);
        CHECK(std::fabs(db(rms(a.L, 0, 0.5f)) - db(rms(b.L, 0, 0.5f))) < 0.2f, "the block size changes the sound");
    }
    /* 13: what it costs: playing, and nothing when nothing plays */
    {
        e.prepare(SR); e.setProgram(FACTORY[2]);
        e.noteOn(1, 60, 0.8f);
        auto t0 = std::chrono::steady_clock::now();
        play(e, 10.0f);
        const double on = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 10.0;
        e.noteOff(1, 60);
        play(e, 14.0f);
        t0 = std::chrono::steady_clock::now();
        play(e, 10.0f);
        const double off = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 10.0;
        std::printf("CPU: playing %.2f %%, silent %.4f %% of a core\n", on, off);
        CHECK(on < 12.0 && off < 0.2, "too dear: %.1f %% / %.2f %%", on, off);
    }
    std::printf(fails ? "%d FAILED\n" : "all tests passed\n", fails);
    return fails ? 1 : 0;
}
