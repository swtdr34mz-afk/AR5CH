/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
/* AR5CH's two effects, each with a mix and two controls.
 *   FX 1   BBD       a bucket-brigade delay: darker the longer it is, its repeats rounded by a companding stage; the
 *                    time glides as its clock would, so turning it bends the pitch; at the top it feeds itself
 *          DIST      a digital distortion: a clipper with its antiderivative (no aliasing), then a tone filter
 *          RING      the voice times a sine, at a fixed pitch or following the keys
 *   FX 2   CHORUS    two bucket brigades a quarter of a turn apart
 *          PHASERS   six all-passes: H with a strong feedback, L with a gentle one, M after the big old floor box (none)
 * A type is changed behind a short fade; EFFECTS off fades to the untouched signal: a true bypass. */
#pragma once
#include "Dsp.h"
#include "Params.h"
#include <algorithm>
#include <vector>
#include "../common/swtd_delay.h"

namespace ar5
{
class Fx
{
public:
    void prepare(float s)
    {
        sr = s;
        size_t n = 1;
        while ((float)n < sr * 2.6f) n <<= 1;
        dl.assign(n, 0.0f);
        size_t c = 1;
        while ((float)c < sr * 0.03f) c <<= 1;
        ch[0].assign(c, 0.0f);
        ch[1].assign(c, 0.0f);
        clear();
    }
    void clear()
    {
        std::fill(dl.begin(), dl.end(), 0.0f);
        for (auto &b : ch) std::fill(b.begin(), b.end(), 0.0f);
        clear1();
        clear2();
        on = mix1 = mix2 = -1.0f;
        now1 = now2 = -1;
        xf1 = xf2 = 0.0f;
    }
    struct Set { bool on; int fx1, fx2; float mix1, a1, b1, mix2, a2, b2, bbdSec, note; };
    void process(float *L, float *R, int n, const Set &s)
    {
        const float k10 = 1.0f - std::exp(-1.0f / (0.008f * sr)), xs = 1.0f / (0.012f * sr);
        if (on < 0.0f) { on = s.on ? 1.0f : 0.0f; mix1 = s.mix1; mix2 = s.mix2; now1 = s.fx1; now2 = s.fx2; xf1 = xf2 = 1.0f; a1 = s.a1; b1 = s.b1; dSm = 0.0f; }
        const float dTgt = clampf(s.bbdSec, 0.004f, 2.5f) * sr, dk = 1.0f - std::exp(-1.0f / (0.09f * sr));
        if (dSm <= 0.0f) dSm = dTgt;
        /* the bucket brigade's own filters: fewer clocks a second, less treble */
        const float bbHz = clampf(7500.0f / (1.0f + 3.0f * s.bbdSec), 2200.0f, 7500.0f), bk = 1.0f - std::exp(-2.0f * PI * bbHz / sr);
        const float hk = 1.0f - std::exp(-2.0f * PI * 70.0f / sr);
        /* DIST: up to +36 dB, the level after it held (measured on a saw); TONE 700 Hz .. 14 kHz */
        const float tk = 1.0f - std::exp(-2.0f * PI * std::min(700.0f * std::pow(20.0f, s.b1), sr * 0.45f) / sr);
        const float ringHz = 20.0f * std::pow(250.0f, s.a1) * (s.b1 >= 0.5f ? std::exp2((s.note - 60.0f) / 12.0f) : 1.0f);
        const float ringInc = std::min(ringHz, sr * 0.45f) / sr;
        const float rate = 0.05f * std::pow(160.0f, s.a2), lInc = rate / sr;
        const float ck = 1.0f - std::exp(-2.0f * PI * 7500.0f / sr);
        const float fbP = now2 == F2_PHASERH ? 0.78f : now2 == F2_PHASERL ? 0.35f : 0.0f;
        for (int i = 0; i < n; i++) {
            on += ((s.on ? 1.0f : 0.0f) - on) * k10;
            if (std::fabs((s.on ? 1.0f : 0.0f) - on) < 1e-5f) on = s.on ? 1.0f : 0.0f;
            mix1 += (s.mix1 - mix1) * k10;
            mix2 += (s.mix2 - mix2) * k10;
            a1 += (s.a1 - a1) * k10;
            if (now1 != s.fx1) { xf1 -= xs; if (xf1 <= 0.0f) { xf1 = 0.0f; now1 = s.fx1; clear1(); } }
            else if (xf1 < 1.0f) xf1 = minf(1.0f, xf1 + xs);
            if (now2 != s.fx2) { xf2 -= xs; if (xf2 <= 0.0f) { xf2 = 0.0f; now2 = s.fx2; clear2(); } }
            else if (xf2 < 1.0f) xf2 = minf(1.0f, xf2 + xs);
            float x = 0.5f * (L[i] + R[i]), y = x;                       /* (the voice is mono up to here) */
            /* ---- FX 1 */
            if (now1 == F1_BBD) {
                const float dGain = swtd_dl_move(&dSm, &dDip, dTgt, dk, 1.0f, sr);   /* (a jump dips and is there: no chirp, no bent echo) */
                const size_t m = dl.size() - 1;
                const float p = (float)(dw & m) - dSm, pf = std::floor(p), f = p - pf;
                const long q = (long)pf;
                auto at = [&](long k) { return dl[(size_t)(k + (long)dl.size() * 2) & m]; };
                const float c0 = at(q), c1 = 0.5f * (at(q + 1) - at(q - 1)), c2 = at(q - 1) - 2.5f * at(q) + 2.0f * at(q + 1) - 0.5f * at(q + 2),
                            c3 = 0.5f * (at(q + 2) - at(q - 1)) + 1.5f * (at(q) - at(q + 1));
                float w = (((c3 * f + c2) * f + c1) * f + c0) * dGain;
                for (float &z : bl) { z = flushDn(z + (w - z) * bk); w = z; }
                bh = flushDn(bh + (w - bh) * hk);
                w -= bh;
                dl[dw & m] = 1.4f * softT((x + w * s.b1 * 1.06f) * (1.0f / 1.4f));
                dw++;
                y = blend(x, w, mix1 * xf1);
            } else if (now1 == F1_DIST) {
                const float g = 1.0f + 60.0f * a1 * a1;
                const float u = x * g * 1.6f, F = std::fabs(u) < 1.0f ? 0.5f * u * u : std::fabs(u) - 0.5f, du = u - up;
                float w = std::fabs(du) > 1e-3f ? (F - Fp) / du : clampf(0.5f * (u + up), -1.0f, 1.0f);
                up = u;
                Fp = F;
                w *= 0.62f / (1.0f + 4.8f * a1 - 2.8f * a1 * a1);
                t1 = flushDn(t1 + (w - t1) * tk);
                t2 = flushDn(t2 + (t1 - t2) * tk);
                y = x + (t2 - x) * mix1 * xf1;
            } else if (now1 == F1_RING) {
                rp += ringInc;
                rp -= std::floor(rp);
                y = x + (x * sinTurn(rp) * 1.35f - x) * mix1 * xf1;
            }
            /* ---- FX 2 */
            float l = y, r = y;
            ph += lInc;
            if (ph >= 1.0f) ph -= 1.0f;
            const float tl = 1.0f - 4.0f * std::fabs(ph - 0.5f);
            float p2 = ph + 0.25f;
            if (p2 >= 1.0f) p2 -= 1.0f;
            const float tr = 1.0f - 4.0f * std::fabs(p2 - 0.5f), mm = mix2 * xf2;
            if (now2 == F2_CHORUS) {
                const size_t m = ch[0].size() - 1;
                ch[0][cw & m] = ch[1][cw & m] = y;
                auto tap = [&](std::vector<float> &b, float d) {
                    const float df = std::floor(d), f = d - df;
                    const float u0 = b[(cw - (size_t)df) & m], u1 = b[(cw - (size_t)df - 1) & m];
                    return u0 + f * (u1 - u0);
                };
                const float wl = tap(ch[0], (0.0065f + 0.0045f * s.b2 * tl) * sr), wr = tap(ch[1], (0.0065f + 0.0045f * s.b2 * tr) * sr);
                cw++;
                cl[0] = flushDn(cl[0] + (wl - cl[0]) * ck);
                cl[1] = flushDn(cl[1] + (wr - cl[1]) * ck);
                l = y * (1.0f - 0.35f * mm) + cl[1] * mm * 0.85f;
                r = y * (1.0f - 0.35f * mm) + cl[0] * mm * 0.85f;
            } else if (now2 >= F2_PHASERH) {
                const bool m = now2 == F2_PHASERM;
                float out[2];
                for (int c = 0; c < 2; c++) {
                    if (c == 1 && m) { out[1] = out[0]; break; }         /* (M: one path, as the box) */
                    const float t = 0.5f + 0.5f * (c ? tr : tl);
                    const float hz = m ? 160.0f * fexp2(s.b2 * t * 3.4f + 1.1f * (1.0f - s.b2)) : 260.0f * fexp2(s.b2 * t * 3.8f + 1.4f * (1.0f - s.b2));
                    float w = y + fbP * pfb[c];
                    for (int k = 0; k < 6; k++) {
                        const float fk = std::min(hz * (m ? SPREAD_M[k] : 1.0f), sr * 0.4f), g = tanR(PI * fk / sr), a = (g - 1.0f) / (g + 1.0f);
                        const float o = a * w + pz[c][k];
                        pz[c][k] = flushDn(w - a * o);
                        w = o;
                    }
                    pfb[c] = softT(w);
                    out[c] = w;
                }
                const float gl = 1.0f / (1.0f + 0.35f * fbP);
                l = y + (0.5f * (y + out[0]) * 1.7f * gl - y) * std::min(1.0f, mm * 2.0f) + (mm > 0.5f ? (mm - 0.5f) * (out[0] - y) * 0.6f : 0.0f);
                r = y + (0.5f * (y + out[1]) * 1.7f * gl - y) * std::min(1.0f, mm * 2.0f) + (mm > 0.5f ? (mm - 0.5f) * (out[1] - y) * 0.6f : 0.0f);
            }
            L[i] = x + (l - x) * on;
            R[i] = x + (r - x) * on;
        }
    }

private:
    static constexpr float SPREAD_M[6] = {0.55f, 0.75f, 1.0f, 1.35f, 1.9f, 2.7f};
    static inline float tanR(float w)
    {
        const float w2 = w * w;
        return w * (135135.0f + w2 * (-17325.0f + w2 * 378.0f)) / (135135.0f + w2 * (-62370.0f + w2 * (3150.0f - w2 * 28.0f)));
    }
    static inline float blend(float x, float w, float m) { return x * minf(1.0f, 2.0f - 2.0f * m) + w * minf(1.0f, 2.0f * m); }
    void clear1()
    {
        std::fill(dl.begin(), dl.end(), 0.0f);
        bl[0] = bl[1] = bl[2] = bh = up = Fp = t1 = t2 = rp = dSm = 0.0f;
    }
    void clear2()
    {
        for (auto &b : ch) std::fill(b.begin(), b.end(), 0.0f);
        std::memset(pz, 0, sizeof pz);
        cl[0] = cl[1] = pfb[0] = pfb[1] = 0.0f;
    }
    float sr = 48000.0f, on = -1.0f, mix1 = 0, mix2 = 0, a1 = 0, b1 = 0, xf1 = 0, xf2 = 0;
    int now1 = -1, now2 = -1;
    std::vector<float> dl, ch[2];
    size_t dw = 0, cw = 0;
    float dSm = 0, dDip = 1, bl[3] = {}, bh = 0, up = 0, Fp = 0, t1 = 0, t2 = 0, rp = 0, ph = 0, cl[2] = {}, pz[2][6] = {}, pfb[2] = {};
};
} // namespace ar5
