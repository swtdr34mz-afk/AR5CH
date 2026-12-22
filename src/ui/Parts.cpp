/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
#include "Parts.h"
#include <cmath>

namespace parts
{
using namespace juce;
static inline float hash(int x, int y, uint32 s)
{
    uint32 h = (uint32)x * 374761393u + (uint32)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffu) * (1.0f / 65535.0f);
}
static inline float ss(float a, float b, float x) { const float t = jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
static inline float noise1(float x, uint32 s) { const float f = std::floor(x), t = x - f; const int i = (int)f; return hash(i, 7, s) + (hash(i + 1, 7, s) - hash(i, 7, s)) * t * t * (3.0f - 2.0f * t); }

Image knob(float d, bool bright, bool pointer, float angle, uint32 seed, float scale)
{
    const float size = d * 1.6f, R = d * 0.5f;
    const int n = jmax(8, (int)std::ceil(size * scale));
    Image img(Image::ARGB, n, n, true, SoftwareImageType());
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    const float mid = size * 0.5f, inv = 1.0f / scale, aa = 0.75f * inv;
    const float two = MathConstants<float>::twoPi;
    const float off = (hash(1, 2, seed) - 0.5f) * 0.05f;                    /* (no pointer printed quite straight) */
    const float wear = hash(3, 4, seed), lamp = -2.35f;                     /* (the lamp: up to the left) */
    const float N = 22.0f, capR = R * 0.70f, turn = angle + off;
    const float ca = std::cos(turn), sa = std::sin(turn);
    for (int py = 0; py < n; py++)
        for (int px = 0; px < n; px++) {
            const float x = ((float)px + 0.5f) * inv - mid, y = ((float)py + 0.5f) * inv - mid;
            const float r = std::sqrt(x * x + y * y), th = std::atan2(y, x);
            /* the shadow: long and soft, the knob is tall */
            float sh = 0.0f;
            {
                const float t = jlimit(0.0f, 1.0f, (x * 0.45f + y * 0.89f) / (R * 1.2f));
                const float cx = R * 0.22f * t, cy = R * 0.42f * t, q = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
                sh = 0.72f * (1.0f - ss(R * 0.82f, R * 1.22f, q));
                sh *= 1.0f - ss(size * 0.42f, size * 0.5f, jmax(std::fabs(x), std::fabs(y)));
            }
            const float loc = th - turn;                                    /* (the knob's own angle) */
            const float sc = 0.5f + 0.5f * std::cos(N * loc);
            const float edge = R * (0.955f + 0.045f * sc);
            const float cov = 1.0f - ss(edge - aa, edge + aa, r);
            float cr = 0, cg = 0, cb = 0;
            if (cov > 0.0f) {
                /* the side: black plastic, its flutes catching the lamp */
                const float face = std::cos(th - lamp), rib = std::sin(N * loc) * 0.55f;
                const float side = ss(capR, R, r);
                float v = 0.058f + 0.115f * jmax(0.0f, face * 0.9f + rib * std::sin(th - lamp)) + 0.030f * sc * (0.4f + 0.6f * jmax(0.0f, face));
                v *= 1.0f - 0.5f * side * jmax(0.0f, -face);
                v += 0.16f * ss(0.86f, 1.0f, side) * jmax(0.0f, face) * sc;                          /* (the lower rim's edge) */
                /* handled: the ribs a little shiny, dust down between them */
                const float w = noise1(loc * 5.0f + 20.0f, seed);
                v += 0.030f * wear * w * sc + 0.028f * (1.0f - sc) * noise1(loc * 9.0f + 60.0f, seed + 5u) * (0.3f + wear);
                cr = cg = cb = v;
                cb += 0.006f;
                /* the step up to the cap: a dark gap, a thin bevel in the light */
                const float gap = ss(capR * 1.10f, capR * 1.03f, r);
                cr += (0.012f - cr) * gap; cg += (0.012f - cg) * gap; cb += (0.013f - cb) * gap;
                /* the cap: spun metal - the lamp drawn out into rays across its grooves */
                const float cap = 1.0f - ss(capR - aa, capR + aa, r);
                if (cap > 0.0f) {
                    const float a = th - lamp, c1 = std::fabs(std::cos(a)), c2 = std::fabs(std::cos(a - 1.12f)), c3 = std::fabs(std::cos(a + 0.62f));
                    const float ray = std::pow(c1, 9.0f) + 0.55f * std::pow(c2, 16.0f) + 0.35f * std::pow(c3, 26.0f);
                    const float groove = 0.5f + 0.5f * hash((int)(r * 9.0f), 11, seed), fine = noise1(th * 38.0f + 300.0f, seed + 9u);
                    float m = bright ? 0.40f + 0.44f * ray + 0.05f * (groove - 0.5f) + 0.06f * (fine - 0.5f) : 0.030f + 0.34f * ray * (0.75f + 0.5f * (fine - 0.5f)) + 0.012f * groove;
                    if (bright) m *= 0.93f + 0.07f * (1.0f - r / capR);
                    /* a thumb's trace, a hairline scratch: they turn with the knob */
                    const float ux = x * ca + y * sa, uy = -x * sa + y * ca;
                    const float tx = (hash(5, 6, seed) - 0.5f) * capR, ty = (hash(6, 7, seed) - 0.5f) * capR;
                    const float smear = std::exp(-((ux - tx) * (ux - tx) + (uy - ty) * (uy - ty) * 1.8f) / (capR * capR * 0.16f));
                    m *= 1.0f - 0.10f * smear * (0.4f + wear);
                    const float sa2 = hash(8, 9, seed) * two, sd = ux * std::cos(sa2) + uy * std::sin(sa2) - ty * 0.6f, sl = -ux * std::sin(sa2) + uy * std::cos(sa2);
                    if (wear > 0.45f && std::fabs(sl) < capR * 0.35f) m += 0.10f * std::exp(-sd * sd * 60.0f) * (1.0f - std::fabs(sl) / (capR * 0.35f));
                    const float bev = ss(capR * 0.90f, capR * 0.97f, r);
                    m += bev * (bright ? 0.30f : 0.22f) * std::cos(a) + (bright ? 0.0f : 0.02f);
                    m = jlimit(0.0f, 1.0f, m);
                    cr += (m * 0.985f - cr) * cap; cg += (m - cg) * cap; cb += (m * 1.02f - cb) * cap;
                }
                if (pointer) {                                              /* the white mark: over the edge and down the side */
                    const float ux = x * ca + y * sa, uy = std::fabs(-x * sa + y * ca), hw = d * 0.042f;
                    const float in = (1.0f - ss(hw - aa, hw + aa, uy)) * ss(R * 0.60f - aa, R * 0.60f + aa, ux) * (1.0f - ss(R * 0.985f, R * 1.0f, r));
                    const float pv = (0.80f + 0.12f * jmax(0.0f, face)) * (1.0f - 0.14f * wear * noise1(ux * 2.0f + 9.0f, seed + 3u));
                    cr += (pv - cr) * in; cg += (pv * 0.995f - cg) * in; cb += (pv * 0.98f - cb) * in;
                }
            }
            const float al = cov + (1.0f - cov) * sh;
            if (al <= 0.002f) { bd.setPixelColour(px, py, Colours::transparentBlack); continue; }
            const float k = cov / al;
            bd.setPixelColour(px, py, Colour::fromFloatRGBA(jlimit(0.0f, 1.0f, cr * k), jlimit(0.0f, 1.0f, cg * k), jlimit(0.0f, 1.0f, cb * k), al));
        }
    return img;
}

void key(Graphics &g, Rectangle<float> area, float M, float on, bool down, uint32 seed)
{
    const float v = hash(1, 1, seed), rad = 4.0f;
    auto r = area.reduced(M);
    /* the light on the panel round it: soft, gone before the part ends */
    if (on > 0.01f)
        for (int i = 0; i < 9; i++) {
            const float t = (float)i / 9.0f;
            g.setColour(ICE_DEEP.interpolatedWith(ICE, 0.45f).withAlpha(0.050f * on * (1.0f - t)));
            g.fillRoundedRectangle(r.expanded(1.0f + (M - 2.0f) * t), rad + M * t);
        }
    /* the hole it sits in */
    g.setColour(Colour(0xff030304));
    g.fillRoundedRectangle(r.expanded(1.6f), rad + 1.2f);
    g.setColour(Colours::white.withAlpha(0.10f));
    g.drawLine(r.getX() + 3, r.getBottom() + 1.9f, r.getRight() - 3, r.getBottom() + 1.9f, 0.8f);
    auto b = r.translated((v - 0.5f) * 0.5f, down ? 0.9f : 0.0f);
    /* the body: milky plastic, grey when dark, lit from inside when on (brightest where the lamp in it sits) */
    ColourGradient dark(Colour(0xff4a4e52), 0, b.getY(), Colour(0xff2a2d30), 0, b.getBottom(), false);
    g.setGradientFill(dark);
    g.fillRoundedRectangle(b, rad);
    if (on > 0.01f) {
        ColourGradient l(ICE.interpolatedWith(Colours::white, 0.45f).withAlpha(on), b.getCentreX(), b.getCentreY(), ICE_DEEP.interpolatedWith(ICE, 0.35f).withAlpha(on), b.getX(), b.getY(), true);
        l.addColour(0.62, ICE.withAlpha(on));
        g.setGradientFill(l);
        g.fillRoundedRectangle(b, rad);
    }
    g.setColour(Colours::white.withAlpha(0.20f + 0.25f * on));
    g.drawLine(b.getX() + 4, b.getY() + 0.8f, b.getRight() - 4, b.getY() + 0.8f, 0.9f);
    /* the black face let into it */
    const float inset = jmin(4.6f, b.getHeight() * 0.17f);
    auto f = b.reduced(inset);
    g.setGradientFill(ColourGradient(Colour(0xff17181a), f.getX(), f.getY(), Colour(0xff08090a), f.getX(), f.getBottom(), false));
    g.fillRoundedRectangle(f, 1.6f);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f + 0.03f * v), f.getX(), f.getY(), Colours::transparentWhite, f.getX() + f.getWidth() * 0.6f, f.getBottom(), false));
    g.fillRoundedRectangle(f, 1.6f);
    if (on > 0.01f) {                                                       /* (the rim's light on the face's edge) */
        g.setColour(ICE.withAlpha(0.35f * on));
        g.drawRoundedRectangle(f.reduced(0.3f), 1.6f, 0.7f);
    }
    if (v > 0.6f) {
        const float sx = f.getX() + f.getWidth() * hash(2, 3, seed), sy = f.getY() + f.getHeight() * (0.25f + 0.5f * hash(3, 3, seed));
        g.setColour(Colours::white.withAlpha(0.07f));
        g.drawLine(sx, sy, jmin(f.getRight(), sx + 7.0f), sy - 2.0f, 0.5f);
    }
}

void bar(Graphics &g, Rectangle<float> r, float on, float glow)
{
    if (on > 0.01f && glow > 0.0f)
        for (int i = 0; i < 6; i++) {
            const float t = (float)i / 6.0f;
            g.setColour(ICE.withAlpha(0.07f * on * (1.0f - t)));
            g.fillRoundedRectangle(r.expanded(1.0f + glow * t), 2.0f + glow * t);
        }
    g.setColour(Colour(0xff0c2430).interpolatedWith(ICE.interpolatedWith(Colours::white, 0.25f), on));
    g.fillRoundedRectangle(r, 1.2f);
    if (on > 0.3f) {
        g.setColour(Colours::white.withAlpha(0.55f * on));
        g.fillRoundedRectangle(r.reduced(r.getWidth() * 0.28f, r.getHeight() * 0.12f), 1.0f);
    }
}

Image coat(int w, int h, float scale, Colour base, float lx, float ly, float lr, uint32 seed)
{
    const int W = (int)std::ceil((float)w * scale), H = (int)std::ceil((float)h * scale);
    Image img(Image::RGB, W, H, false, SoftwareImageType());
    Image::BitmapData bd(img, Image::BitmapData::writeOnly);
    const float br = base.getFloatRed(), bg = base.getFloatGreen(), bb = base.getFloatBlue(), inv = 1.0f / scale;
    for (int py = 0; py < H; py++)
        for (int px = 0; px < W; px++) {
            const float x = (float)px * inv, y = (float)py * inv;
            const float dx = (x - lx) / lr, dy = (y - ly) / (lr * 0.72f), q = 1.0f / (1.0f + 2.6f * (dx * dx + dy * dy));
            /* the grain: little bumps, their lamp side lit, the other dark - part of the lacquer, not a dusting on it */
            const int gx = (int)(x * 1.7f), gy = (int)(y * 1.7f);
            const float g0 = hash(gx, gy, seed), g1 = hash(gx + 1, gy + 1, seed), bump = g0 - g1;
            const float slow = hash((int)(x / 7.0f), (int)(y / 7.0f), seed + 1u) - 0.5f;
            const float v = 0.78f + 1.35f * q + bump * (0.10f + 0.42f * q) + slow * 0.02f;
            const float t = 1.0f - 0.20f * (y / (float)h);
            bd.setPixelColour(px, py, Colour::fromFloatRGBA(jlimit(0.0f, 1.0f, br * v * t), jlimit(0.0f, 1.0f, bg * v * t), jlimit(0.0f, 1.0f, bb * v * t), 1.0f));
        }
    return img;
}

void well(Graphics &g, Rectangle<float> r, float t, Colour floor)
{
    auto in = r.reduced(t);
    auto quad = [&](Point<float> a, Point<float> b, Point<float> c, Point<float> d, Colour c0, Colour c1, bool vert) {
        Path p;
        p.addQuadrilateral(a.x, a.y, b.x, b.y, c.x, c.y, d.x, d.y);
        auto bo = p.getBounds();
        g.setGradientFill(vert ? ColourGradient(c0, 0, bo.getY(), c1, 0, bo.getBottom(), false) : ColourGradient(c0, bo.getX(), 0, c1, bo.getRight(), 0, false));
        g.fillPath(p);
    };
    g.setColour(floor);
    g.fillRect(in.expanded(0.5f));
    quad(r.getTopLeft(), r.getTopRight(), in.getTopRight(), in.getTopLeft(), Colour(0xff0a0b0c), Colour(0xff020203), true);
    quad(r.getTopLeft(), in.getTopLeft(), in.getBottomLeft(), r.getBottomLeft(), Colour(0xff0d0e0f), Colour(0xff060607), false);
    quad(in.getBottomLeft(), in.getBottomRight(), r.getBottomRight(), r.getBottomLeft(), Colour(0xff1c1e20), Colour(0xff34373a), true);
    quad(r.getTopRight(), r.getBottomRight(), in.getBottomRight(), in.getTopRight(), Colour(0xff222427), Colour(0xff303336), false);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.75f), 0, in.getY(), Colours::transparentBlack, 0, in.getY() + t * 1.6f, false));
    g.fillRect(in.withHeight(t * 1.6f));
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.45f), in.getX(), 0, Colours::transparentBlack, in.getX() + t, 0, false));
    g.fillRect(in.withWidth(t));
    g.setColour(Colours::black.withAlpha(0.8f));
    g.drawRoundedRectangle(r.expanded(0.8f), 3.0f, 1.6f);
    g.setColour(Colours::white.withAlpha(0.13f));
    g.drawLine(r.getX() + 2, r.getBottom() + 2.0f, r.getRight() - 2, r.getBottom() + 2.0f, 0.9f);
    g.setColour(Colours::white.withAlpha(0.06f));
    g.drawLine(in.getX(), in.getBottom(), in.getRight(), in.getBottom(), 0.7f);
}
} // namespace parts
