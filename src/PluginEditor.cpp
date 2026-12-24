/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "../common/SwtdGrip.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "ui/Parts.h"
#include "../common/SwtdPicture.h"

using namespace rvui;
using namespace ar5;
using Panel = Ar5chPanel;
using Proc = Ar5chProcessor;
using juce::Colour;
using Rect = juce::Rectangle<float>;
using juce::Justification;
using parts::ICE;
using parts::PRINT;

namespace
{
constexpr float PI_ = 3.14159265f;
constexpr float TOP = 50.0f, SWEEP = 150.0f * PI_ / 180.0f;
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

/* the parameters by category, as PARAM turns through them */
struct Cat { const char *name; int first, last; };
const Cat CATS[] = {{"OSCILLATOR 1", P_O1FREQ, P_SYNC}, {"OSCILLATOR 2", P_O2FREQ, P_O2LOW}, {"OSCILLATORS", P_SLOP, P_SLOP}, {"MIXER", P_MIX1, P_NOISE},
    {"LOW-PASS FILTER", P_CUT, P_LPVEL}, {"HIGH-PASS FILTER", P_HCUT, P_HPVEL}, {"FILTER ENVELOPE", P_LPAMT, P_FR}, {"AMP ENVELOPE", P_AAMT, P_AR}, {"ENVELOPES", P_EATT, P_EDEC},
    {"LFO", P_LFREQ, P_LAMT}, {"LFO DESTINATION", P_L_O1, P_L_VCA}, {"MODULATION SOURCE", P_PMFENV, P_PMOSC2}, {"MODULATION DEST.", P_M_O1, P_M_HP},
    {"SLIDER", P_SLIDER, P_LATCH}, {"SLIDER DESTINATION", P_S_O1, P_S_FX2}, {"AFTERTOUCH", P_ATAMT, P_ATAMT}, {"AFTERTOUCH DEST.", P_AT_O1, P_AT_LFO}, {"EFFECTS", P_FXON, P_FX2P2},
    {"GLIDE", P_GLIDE, P_GLON}, {"KEYS", P_KEYMODE, P_SCALE}, {"ARPEGGIATOR", P_ARP, P_HOLD}, {"SEQUENCER / CLOCK", P_DIV, P_TEMPO}, {"MASTER", P_MTUNE, P_MVOL}};
int catOf(int p) { for (int i = 0; i < (int)std::size(CATS); i++) if (p >= CATS[i].first && p <= CATS[i].last) return i; return 0; }

juce::String text(Proc &P, int p)
{
    int16_t all[NPARAM];
    for (int i : {P_LSYNC, P_LSHAPE, P_FX1, P_FX1SYNC}) all[i] = (int16_t)P.value(i);
    char t[40];
    paramText(p, P.value(p), t, sizeof t, all);
    return t;
}
/* its name: the two effects' controls are called what they do now */
juce::String nameOf(Proc &P, int p)
{
    auto fx = [&](int f, int k) { juce::String n(fxParamName(f, P.value(f ? P_FX2 : P_FX1), k)); return "FX " + juce::String(f + 1) + " " + (n.isEmpty() ? "PARAM " + juce::String(k + 1) : n); };
    switch (p) {
    case P_FX1P1: return fx(0, 0);
    case P_FX1P2: return fx(0, 1);
    case P_FX2P1: return fx(1, 0);
    case P_FX2P2: return fx(1, 1);
    default: return juce::String(PARAMS[p].name).toUpperCase();
    }
}
juce::String noteName(int n)
{
    static const char *nm[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return juce::String(nm[((n % 12) + 12) % 12]) + juce::String(n / 12 - 2);   /* (C3 = MIDI 60) */
}
bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu()) return false;
    if (p != nullptr) swtd::MidiLearn::showMenuFor(c, p);
    return true;
}
/* a print on the panel, fitted into its room, never over it */
thread_local std::vector<Rect> *printedAt = nullptr;                          /* (while the panel is painted: where its print is - dust keeps off it) */
void print(juce::Graphics &g, const juce::String &t, float cx, float cy, float size, float room = 120.0f, float alpha = 1.0f, bool bold = false, Justification j = Justification::centred)
{
    g.setColour(PRINT.withAlpha(alpha));
    g.setFont(font(bold ? Face::title : Face::label, size));
    g.drawFittedText(t, Rect(room, size * 1.5f).withCentre({cx, cy}).toNearestInt(), j, 1, 0.8f);
    if (printedAt) printedAt->push_back(Rect(j == Justification(Justification::centred) ? juce::jmin(room, textWidth(font(bold ? Face::title : Face::label, size), t)) : room, size * 1.2f).withCentre({cx, cy}));
}
/* the second function: black on a light box, as printed under the keys */
void tag(juce::Graphics &g, const juce::String &t, float cx, float cy, float size = 11.5f)
{
    auto f = font(Face::title, size);
    auto r = Rect(textWidth(f, t) + 9.0f, size + 4.0f).withCentre({cx, cy});
    if (printedAt) printedAt->push_back(r);
    g.setColour(Colour(0xffa9aeb1));
    g.fillRect(r);
    g.setColour(Colour(0xff101113));
    g.setFont(f);
    g.drawText(t, r, Justification::centred);
}
/* a section: a rounded line with its name set into the top (and its place for the section zoom) */
void frame(juce::Graphics &g, Rect r, const juce::String &name, float size = 15.0f)
{
    auto f = font(Face::title, size);
    const float tw = textWidth(f, name) + 18.0f, cx = r.getCentreX(), k = 6.0f;
    juce::Path p;
    p.startNewSubPath(cx + tw * 0.5f, r.getY());
    p.lineTo(r.getRight() - k, r.getY());
    p.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + k);
    p.lineTo(r.getRight(), r.getBottom() - k);
    p.quadraticTo(r.getRight(), r.getBottom(), r.getRight() - k, r.getBottom());
    p.lineTo(r.getX() + k, r.getBottom());
    p.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - k);
    p.lineTo(r.getX(), r.getY() + k);
    p.quadraticTo(r.getX(), r.getY(), r.getX() + k, r.getY());
    p.lineTo(cx - tw * 0.5f, r.getY());
    g.setColour(PRINT.withAlpha(0.80f));
    g.strokePath(p, juce::PathStrokeType(1.8f));
    print(g, name, cx, r.getY(), size, tw, 1.0f, true);
    if (printedAt) for (auto &l : {r.withHeight(1.0f), r.withTop(r.getBottom() - 1.0f), r.withWidth(1.0f), r.withLeft(r.getRight() - 1.0f)}) printedAt->push_back(l);
    szoom::record(r.expanded(4.0f, 10.0f), Rect(tw, size + 6.0f).withCentre({cx, r.getY()}));
}

/* ------------------------------------------------------------------------------- a knob --- */
/* a parameter's (alt: another one while SHIFT is on), or an endless one that sends its steps */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &pn, juce::RangedAudioParameter *param, int index, float diameter, bool brightCap, juce::uint32 s)
        : panel(pn), q(param), idx(index), d(diameter), bright(brightCap), seed(s) {}
    static Rect boundsAt(float x, float y, float d) { return Rect(d * 1.6f, d * 1.6f).withCentre({x, y}); }
    int menuP = -1;                             /* (an endless one that moves a parameter: that one's menu) */
    int p() const { return alt >= 0 && panel.shift ? alt : idx; }
    juce::RangedAudioParameter *param() const { return p() >= 0 ? panel.proc.param(p()) : q; }
    bool endless() const { return param() == nullptr; }
    void paint(juce::Graphics &g) override
    {
        const float sc = juce::jlimit(1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const float a = endless() ? turned : -SWEEP + 2.0f * SWEEP * param()->getValue();
        const float up = a - PI_ * 0.5f;                                     /* (0: up) */
        if (!img.isValid() || std::abs(a - shownA) > 1e-4f || std::abs(sc - shownS) > 0.01f) {
            img = parts::knob(d, bright, !endless(), up, seed, sc);
            shownA = a;
            shownS = sc;
        }
        g.drawImage(img, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    }
    void poll() override
    {
        if (endless()) return;
        const float v = param()->getValue();
        if (std::abs(v - polled) > 1e-5f) { polled = v; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        right = e.mods.isPopupMenu();
        if (hostMenu(*this, e, menuP >= 0 ? panel.proc.param(menuP) : param())) return;
        startY = e.position.y;
        held = param();
        heldP = p();
        if (held == nullptr) {                                               /* (an endless one: one gesture from the press to the release) */
            if (menuP >= 0) grip.take(panel.proc.param(panel.shift ? P_DIV : menuP));
            return;
        }
        startT = held->getValue();
        swtd::gestureBegin(held);
        if (heldP >= 0) panel.touch(heldP);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (right) return;
        const float dy = startY - e.position.y;
        if (held == nullptr) {
            const int n = (int)(dy / 9.0f);
            if (n != 0) { step(n); startY -= (float)n * 9.0f; }
            return;
        }
        send(held, startT + dy / 240.0f * (e.mods.isShiftDown() ? 0.2f : 1.0f));
        if (heldP >= 0) panel.touch(heldP);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!right && held != nullptr) swtd::gestureEnd(held);
        grip.letGo();
        held = nullptr;
        right = false;
    }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override
    {
        const int n = swtd::wheelSteps(this, w);
        if (!n) return;
        auto *r = param();
        if (r == nullptr) {
            if (menuP >= 0) swtd::gestureTouch(this, panel.proc.param(panel.shift ? P_DIV : menuP));
            step(n);
            return;
        }
        const int steps = r->getNumSteps();
        const float unit = steps > 200 ? (e.mods.isShiftDown() ? 0.002f : 0.01f) : 1.0f / (float)juce::jmax(1, steps - 1);
        send(r, r->getValue() + (float)n * unit);
        swtd::gestureTouch(this, r);
        if (p() >= 0) panel.touch(p());
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        auto *r = param();
        if (e.mods.isPopupMenu() || r == nullptr) return;
        swtd::gestureBegin(r);
        r->setValueNotifyingHost(r->getDefaultValue());
        swtd::gestureEnd(r);
    }
    swtd::Found tip() const
    {
        swtd::Found f;
        f.param = param();
        f.label = p() >= 0 ? juce::String(tipName(p())) : label;
        return f;
    }
    int alt = -1;
    std::function<void(int)> onStep;
    juce::String label;

private:
    static void send(juce::RangedAudioParameter *r, float t)
    {
        const float v = r->convertTo0to1(r->convertFrom0to1(juce::jlimit(0.0f, 1.0f, t)));
        if (v != r->getValue()) r->setValueNotifyingHost(v);
    }
    void step(int n)
    {
        turned += 0.22f * (float)n;
        if (onStep) onStep(n);
        repaint();
    }
    Panel &panel;
    juce::RangedAudioParameter *q, *held = nullptr;
    swtd::Grip grip;
    const int idx;
    int heldP = -1;
    const float d;
    const bool bright;
    const juce::uint32 seed;
    juce::Image img;
    bool right = false;
    float shownA = 99.0f, shownS = 0.0f, polled = -1.0f, startY = 0.0f, startT = 0.0f, turned = 0.0f;
};

/* -------------------------------------------------------------------------------- a key --- */
class Key : public juce::Component, public Panel::Live
{
public:
    enum Icon { NONE, PLAY, REC, DASH };
    static constexpr float M = 9.0f;                                       /* (room for its glow) */
    Key(Panel &pn, juce::String t, juce::uint32 s, Icon i = NONE) : panel(pn), name(std::move(t)), icon(i), seed(s) {}
    static Rect boundsAt(float x, float y, float w, float h) { return Rect(w + 2 * M, h + 2 * M).withCentre({x, y}); }
    void paint(juce::Graphics &g) override
    {
        auto a = getLocalBounds().toFloat();
        const float on = juce::jmax(0.0f, shown);
        parts::key(g, a, M, on, down, seed);
        auto r = a.reduced(M + 5.0f).translated(0.0f, down ? 0.9f : 0.0f);
        const Colour ink = Colour(0xff9da3a7).interpolatedWith(ICE.interpolatedWith(juce::Colours::white, 0.3f), on);
        g.setColour(ink);
        auto c = r.getCentre();
        const float s = r.getHeight() * 0.34f;
        juce::Path p;
        switch (icon) {
        case PLAY: p.addTriangle(c.x - s * 0.8f, c.y - s, c.x - s * 0.8f, c.y + s, c.x + s * 1.1f, c.y); g.fillPath(p); break;
        case REC: g.fillEllipse(Rect(s * 1.9f, s * 1.9f).withCentre(c)); break;
        case DASH: g.fillRoundedRectangle(Rect(s * 4.0f, s * 0.7f).withCentre(c), s * 0.35f); break;
        default:
            g.setFont(font(Face::title, juce::jmin(16.0f, r.getHeight() * 0.88f, 4.0f + (float)getWidth() * 0.135f)));
            g.drawFittedText(label ? label() : name, r.expanded(3.0f, 2.0f).toNearestInt(), Justification::centred, 1, 0.75f);
        }
    }
    void poll() override
    {
        const float v = lit ? lit() : q != nullptr ? (q->getValue() > 0.5f ? 1.0f : 0.0f) : 0.0f;
        const float to = shown < 0.0f ? v : shown + (v - shown) * (v > shown ? 0.75f : 0.45f);   /* (a lamp, not a switch) */
        if (std::abs(to - shown) > 0.012f) { shown = to; repaint(); }
        else if (shown != v && std::abs(v - shown) <= 0.05f) { shown = v; repaint(); }
        if (label) if (auto t = label(); t != shownText) { shownText = t; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, q)) return;
        down = true;
        repaint();
        if (onPress) onPress();
        else if (q != nullptr) {
            swtd::gestureBegin(q);
            q->setValueNotifyingHost(q->getValue() > 0.5f ? 0.0f : 1.0f);
            if (q == panel.proc.param(P_LATCH) && q->getValue() < 0.5f) {    /* (LATCH lets go: the slider falls back) */
                auto *sl = panel.proc.param(P_SLIDER);
                if (sl->getValue() > 0.0f) { swtd::gestureBegin(sl); sl->setValueNotifyingHost(0.0f); swtd::gestureEnd(sl); }
            }
            swtd::gestureEnd(q);
            if (p >= 0) panel.touch(p);
        }
    }
    void mouseUp(const juce::MouseEvent &) override { if (down) { down = false; repaint(); } }
    swtd::Found tip() const { swtd::Found f; f.param = q; f.label = tipLabel.isNotEmpty() ? tipLabel : p >= 0 ? juce::String(tipName(p)) : name; return f; }
    Key *of(int param) { p = param; q = panel.proc.param(param); return this; }
    Key *does(std::function<void()> f, std::function<float()> l = {}) { onPress = std::move(f); lit = std::move(l); return this; }
    Key *tipped(const char *t) { tipLabel = t; return this; }
    juce::RangedAudioParameter *q = nullptr;
    std::function<juce::String()> label;
    juce::String tipLabel;

private:
    Panel &panel;
    juce::String name, shownText;
    const Icon icon;
    const juce::uint32 seed;
    int p = -1;
    std::function<void()> onPress;
    std::function<float()> lit;
    bool down = false;
    float shown = -1.0f;
};

/* ----------------------------------------------------------- a choice: a small lit window --- */
class Choice : public juce::Component, public Panel::Live
{
public:
    Choice(Panel &pn, int param) : panel(pn), p(param) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    static Rect boundsAt(float x, float y, float w) { return Rect(w, 28.0f).withCentre({x, y}); }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(Colour(0xff020203));
        g.fillRoundedRectangle(r.expanded(1.0f), 4.0f);
        g.setColour(Colour(0xff05090d));
        g.fillRoundedRectangle(r, 3.0f);
        g.setColour(Colour(0xffcfeaf7));
        g.setFont(font(Face::label, 14.0f));
        g.drawFittedText(shown, r.reduced(8.0f, 0.0f).withTrimmedRight(10.0f).toNearestInt(), Justification::centredLeft, 1, 0.75f);
        juce::Path t;
        const float x = r.getRight() - 12.0f, y = r.getCentreY();
        t.addTriangle(x - 3.5f, y - 2.0f, x + 3.5f, y - 2.0f, x, y + 2.8f);
        g.setColour(ICE.withAlpha(0.8f));
        g.fillPath(t);
        drawGlass(g, r, 3.0f);
        g.setColour(juce::Colours::white.withAlpha(0.13f));
        g.drawLine(r.getX() + 3, r.getBottom() + 0.9f, r.getRight() - 3, r.getBottom() + 0.9f, 0.7f);
    }
    void poll() override { auto t = text(panel.proc, p); if (t != shown) { shown = t; repaint(); } }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, panel.proc.param(p))) return;
        juce::PopupMenu m;
        const int now = panel.proc.value(p), was = now;
        juce::ignoreUnused(was);
        for (int v = PARAMS[p].lo; v <= PARAMS[p].hi; v++) {
            char t[40];
            paramText(p, v, t, sizeof t);
            m.addItem(v - PARAMS[p].lo + 1, t, true, v == now);
        }
        juce::Component::SafePointer<Choice> self(this);
        m.setLookAndFeel(&getLookAndFeel());
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self](int r) {
            if (self && r > 0) { self->panel.proc.setValue(self->p, PARAMS[self->p].lo + r - 1); self->panel.touch(self->p); }
        });
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        const int n = swtd::wheelSteps(this, w), v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, panel.proc.value(p) - n);
        if (n && v != panel.proc.value(p)) { panel.proc.setValue(p, v); panel.touch(p); }
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }

private:
    Panel &panel;
    const int p;
    juce::String shown;
};

/* ----------------------------------------------------- the slider: a strip to the touch --- */
class Strip : public juce::Component, public Panel::Live
{
public:
    Strip(Panel &pn, bool upright) : panel(pn), up(upright) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        const float L = up ? r.getHeight() : r.getWidth() - 20.0f;            /* (room at both ends for the light) */
        const int n = up ? 8 : 16;
        for (int i = 0; i < n; i++) {
            const float a = L * ((float)i + 0.5f) / (float)n, on = juce::jlimit(0.0f, 1.0f, shown * (float)n - (float)i);
            auto b = up ? Rect(8.0f, L / (float)n - 12.0f).withCentre({r.getRight() - 26.0f, r.getBottom() - a}) : Rect(L / (float)n - 7.0f, 6.0f).withCentre({r.getX() + 10.0f + a, r.getCentreY()});
            parts::bar(g, b, on, up ? 13.0f : 7.0f);
        }
        if (touching && up) {                                               /* (the fingertip's place, faint in the coat) */
            const float y = r.getBottom() - shown * L;
            g.setGradientFill(juce::ColourGradient(ICE.withAlpha(0.13f), r.getCentreX() - 12.0f, y, ICE.withAlpha(0.0f), r.getCentreX() - 12.0f, y + 40.0f, true));
            g.fillEllipse(Rect(80.0f, 80.0f).withCentre({r.getCentreX() - 12.0f, y}).getIntersection(r));
        }
    }
    void poll() override
    {
        const float v = panel.proc.param(P_SLIDER)->getValue();
        if (std::abs(v - shown) > 0.002f) { shown = v; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto *q = panel.proc.param(P_SLIDER);
        right = e.mods.isPopupMenu();
        if (hostMenu(*this, e, q)) return;
        swtd::gestureBegin(q);
        touching = true;
        to(e);
    }
    void mouseDrag(const juce::MouseEvent &e) override { if (touching) to(e); }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!touching) return;
        auto *q = panel.proc.param(P_SLIDER);
        if (!panel.proc.value(P_LATCH)) q->setValueNotifyingHost(0.0f);     /* (let go: back down, unless LATCH holds it) */
        swtd::gestureEnd(q);
        touching = false;
        repaint();
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(P_SLIDER); f.label = "SLIDER"; return f; }

private:
    Panel &panel;
    const bool up;
    bool touching = false, right = false;
    float shown = -1.0f;
    void to(const juce::MouseEvent &e)
    {
        const float t = up ? 1.0f - (e.position.y - 6.0f) / ((float)getHeight() - 12.0f) : (e.position.x - 16.0f) / ((float)getWidth() - 32.0f);
        panel.proc.param(P_SLIDER)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, t));
        panel.touch(P_SLIDER);
    }
};

/* ------------------------------------------------------------------------- the thirteen pads --- */
class Pads : public juce::Component, public Panel::Live
{
public:
    explicit Pads(Panel &pn) : panel(pn) {}
    ~Pads() override { release(); }
    static constexpr float PW = 75, PH = 101;
    static bool top(int i) { return i == 1 || i == 3 || i == 6 || i == 8 || i == 10; }
    static Rect pad(int i)
    {
        static const float FX[13] = {0, 52.5f, 105, 157.5f, 210, 315, 367.5f, 420, 472.5f, 525, 577.5f, 630, 735};
        return Rect(FX[i], top(i) ? 0.0f : 113.0f, PW, PH).translated(8.0f, 8.0f);
    }
    int note(int i) const                                                 /* (-1: silent in this scale) */
    {
        static const int FRONT[13] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6, 7};
        const int sc = panel.proc.value(P_SCALE), base = 48 + 12 * panel.octave + panel.semitone;
        if (sc == 0) return juce::jlimit(0, 127, base + i);
        return top(i) ? -1 : juce::jlimit(0, 127, base + scaleNote(sc, FRONT[i]));
    }
    void paint(juce::Graphics &g) override
    {
        for (int i = 0; i < 13; i++) {
            auto r = pad(i);
            const bool lit = (shown >> i) & 1, dead = note(i) < 0;
            if (lit)
                for (int k = 0; k < 7; k++) {
                    g.setColour(ICE.withAlpha(0.05f * (1.0f - (float)k / 7.0f)));
                    g.fillRoundedRectangle(r.expanded(1.0f + (float)k), 4.0f + (float)k);
                }
            if (top(i)) {
                if (lit) {
                    g.setGradientFill(juce::ColourGradient(ICE.withAlpha(0.42f), r.getCentreX(), r.getCentreY(), ICE.withAlpha(0.08f), r.getX(), r.getY(), true));
                    g.fillRoundedRectangle(r, 3.0f);
                }
                g.setColour((lit ? ICE : PRINT).withAlpha(dead ? 0.22f : 0.85f));
                g.drawRoundedRectangle(r.reduced(1.2f), 3.0f, 2.4f);
            } else {
                /* a printed field on the touch surface: matt, a shade worn where fingers land */
                juce::ColourGradient m(Colour(0xffaeb3b6), r.getX(), r.getY(), Colour(0xff8f9497), r.getRight(), r.getBottom(), false);
                if (lit) m = juce::ColourGradient(ICE.interpolatedWith(juce::Colours::white, 0.6f), r.getCentreX(), r.getCentreY(), ICE.interpolatedWith(Colour(0xff8f9497), 0.25f), r.getX(), r.getY(), true);
                g.setGradientFill(m);
                g.fillRoundedRectangle(r, 3.0f);
                juce::Random rn(40 + i * 7);
                const float wx = r.getCentreX() + (rn.nextFloat() - 0.5f) * 16.0f, wy = r.getCentreY() + (rn.nextFloat() - 0.2f) * 26.0f, ww = 20.0f + 12.0f * rn.nextFloat();
                g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.03f + 0.05f * rn.nextFloat()), wx, wy, juce::Colours::transparentBlack, wx + ww, wy, true));
                g.fillEllipse(Rect(ww * 2, ww * 2).withCentre({wx, wy}));
                g.setColour(juce::Colours::white.withAlpha(0.18f));
                g.drawLine(r.getX() + 3, r.getY() + 0.7f, r.getRight() - 3, r.getY() + 0.7f, 0.8f);
            }
            g.setColour(top(i) ? PRINT.withAlpha(dead ? 0.25f : 0.9f) : Colour(0xff17191b));
            g.setFont(font(Face::title, 14.0f));
            g.drawText(juce::String(i + 1), r.reduced(8.0f, 6.0f), Justification::topLeft);
            if (!dead) {
                g.setColour(top(i) ? (lit ? juce::Colours::white : PRINT.withAlpha(0.6f)) : Colour(0xff17191b).withAlpha(0.9f));
                g.setFont(font(Face::label, 12.0f));
                g.drawText(noteName(note(i)), r.reduced(8.0f, 6.0f), Justification::bottomRight);
            }
        }
    }
    void poll() override
    {
        const int n = panel.proc.noteNow.load();
        int m = 0;
        for (int i = 0; i < 13; i++) if (i == held || (n >= 0 && note(i) == n)) m |= 1 << i;
        const int k = panel.proc.value(P_SCALE) * 1000 + (panel.octave * 12 + panel.semitone);
        if (m != shown || k != key) { shown = m; key = k; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu()) press(e.position); }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        const int i = at(e.position);
        if (i >= 0 && i != held) {                                          /* (sliding from pad to pad plays legato) */
            const int old = playing;
            playing = -1;
            press(e.position);
            if (old >= 0) send(juce::MidiMessage::noteOff(1, old));
        }
    }
    void mouseUp(const juce::MouseEvent &) override { release(); }
    swtd::Found tip() const { swtd::Found f; f.label = "PADS"; return f; }

private:
    Panel &panel;
    int shown = -1, key = -9999, held = -1, playing = -1;
    int at(juce::Point<float> p) const { for (int i = 0; i < 13; i++) if (pad(i).contains(p) && note(i) >= 0) return i; return -1; }
    void press(juce::Point<float> p)
    {
        const int i = at(p);
        if (i < 0) return;
        held = i;
        playing = note(i);
        send(juce::MidiMessage::noteOn(1, playing, juce::jlimit(0.35f, 1.0f, 0.45f + 0.6f * (p.y - pad(i).getY()) / PH)));   /* (lower on the pad: harder) */
    }
    void release()
    {
        if (playing >= 0) send(juce::MidiMessage::noteOff(1, playing));
        playing = held = -1;
    }
    void send(juce::MidiMessage m) { m.setTimeStamp(nowMs() * 0.001); panel.proc.uiMidi.addMessageToQueue(m); }
};

/* ------------------------------------------------------------------------------- the display --- */
class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &pn) : panel(pn) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    juce::StringArray lines() const
    {
        auto &P = panel.proc;
        const int pr = P.getCurrentProgram();
        juce::StringArray l;
        l.add(pr < NFACTORY ? "F" + juce::String(pr + 1).paddedLeft('0', 2) : "U" + juce::String(pr - NFACTORY + 1).paddedLeft('0', 2));
        l.add("BPM " + juce::String(juce::roundToInt(P.bpmNow.load())));
        l.add(P.programName() + (P.edited() ? " *" : ""));
        if (P.recOn.load()) {
            const int s = P.stepNow.load();
            l.add("RECORD - STEP " + juce::String(s + 1));
            l.add("HOLD Tie");
            l.add("ARP Rest");
        } else if (panel.saying()) {
            l.add("");
            l.add(panel.message);
            l.add("");
        } else {
            l.add(CATS[catOf(panel.cur)].name);
            l.add(PARAMS[panel.cur].name);
            if (panel.cur == P_FX1P1 || panel.cur == P_FX1P2 || panel.cur == P_FX2P1 || panel.cur == P_FX2P2) l.set(4, nameOf(P, panel.cur));
            l.add(text(P, panel.cur));
        }
        return l;
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(2.0f);
        g.setColour(Colour(0xff000000));
        g.fillRoundedRectangle(r.expanded(1.5f), 6.0f);
        g.setGradientFill(juce::ColourGradient(Colour(0xff15171a), r.getX(), r.getY(), Colour(0xff08090a), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        auto s = r.reduced(14.0f, 13.0f);
        g.setColour(Colour(0xff02060b));
        g.fillRect(s);
        const Colour px(0xffdcf3ff);
        auto l = lines();
        auto in = s.reduced(7.0f, 4.0f);
        auto a = in.removeFromTop(22.0f);
        g.setColour(px);
        g.setFont(font(Face::title, 18.0f));
        g.drawText(l[0], a, Justification::centredLeft);
        g.setFont(font(Face::label, 15.0f));
        g.drawText(l[1], a, Justification::centredRight);
        g.setFont(font(Face::title, 19.0f));
        g.drawFittedText(l[2], in.removeFromTop(24.0f).toNearestInt(), Justification::centredLeft, 1, 0.75f);
        g.setColour(px.withAlpha(0.75f));
        g.setFont(font(Face::label, 12.0f));
        g.drawText(l[3], in.removeFromTop(17.0f), Justification::centredLeft);
        auto b = Rect(s.getX(), in.getY() + 1.0f, s.getWidth(), s.getBottom() - in.getY() - 2.0f).reduced(3.0f, 0.0f);
        g.setColour(px.withAlpha(0.92f));
        g.fillRect(b);
        g.setColour(Colour(0xff02060b));
        g.setFont(font(Face::title, 17.0f));
        auto t = b.reduced(5.0f, 0.0f);
        const float vw = l[5].isEmpty() ? 0.0f : juce::jmin(t.getWidth() * 0.5f, textWidth(font(Face::title, 17.0f), l[5]) + 6.0f);
        g.drawFittedText(l[5], t.removeFromRight(vw).toNearestInt(), Justification::centredRight, 1, 0.7f);
        g.drawFittedText(l[4], t.toNearestInt(), Justification::centredLeft, 1, 0.65f);
        g.setGradientFill(juce::ColourGradient(ICE.withAlpha(0.05f), s.getCentreX(), s.getCentreY(), ICE.withAlpha(0.0f), s.getRight(), s.getCentreY(), true));
        g.fillRect(s);
        drawGlass(g, r, 5.0f);
    }
    void poll() override { auto t = lines().joinIntoString("|"); if (t != shown) { shown = t; repaint(); } }
    void mouseDown(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu()) panel.programMenu(getScreenBounds()); }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override { if (const int n = swtd::wheelSteps(this, w)) panel.stepValue(n); }
    swtd::Found tip() const { swtd::Found f; f.label = "DISPLAY"; return f; }

private:
    Panel &panel;
    juce::String shown;
};

/* ------------------------------------------------------------- the top edge's buttons --- */
class TopKey : public juce::Component, public Panel::Live
{
public:
    TopKey(juce::String t, std::function<void()> f, std::function<bool()> l = {}) : name(std::move(t)), click(std::move(f)), lit(std::move(l)) { setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(on ? Colour(0xff10232d) : Colour(0xff17191b));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(on ? ICE.withAlpha(0.85f) : juce::Colours::white.withAlpha(isMouseOver() ? 0.40f : 0.20f));
        g.drawRoundedRectangle(r, 4.0f, on ? 1.4f : 1.0f);
        g.setColour(on ? ICE.interpolatedWith(juce::Colours::white, 0.4f) : PRINT.withAlpha(0.9f));
        g.setFont(font(Face::title, 15.0f));
        g.drawFittedText(label ? label() : name, r.reduced(6.0f, 0.0f).toNearestInt(), Justification::centred, 1, 0.75f);
    }
    void poll() override
    {
        const bool v = lit && lit();
        auto t = label ? label() : juce::String();
        if (v != on || t != shown) { on = v; shown = t; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu() && click) click(); }
    swtd::Found tip() const { swtd::Found f; f.label = tipLabel.isNotEmpty() ? tipLabel : name; return f; }
    juce::String name, tipLabel;
    std::function<void()> click;
    std::function<bool()> lit;
    std::function<juce::String()> label;

private:
    bool on = false;
    juce::String shown;
};

/* ------------------------------------------------- a curve: a wave, an envelope, the LFO --- */
class Curve : public juce::Component, public Panel::Live
{
public:
    enum Of { WAVE1, WAVE2, FILTER, AMP, LFO };
    Curve(Panel &pn, Of w) : panel(pn), of(w) { setInterceptsMouseClicks(false, false); }
    float K(int p) const { return (float)panel.proc.value(p) * 0.001f; }
    std::vector<float> values() const
    {
        switch (of) {
        case WAVE1: return {K(P_O1SHAPE), K(P_O1PW)};
        case WAVE2: return {K(P_O2SHAPE), K(P_O2PW)};
        case FILTER: return {K(P_FA), K(P_FD), K(P_FS), K(P_FR), K(P_EATT) * 2, K(P_EDEC) * 2};
        case AMP: return {K(P_AA), K(P_AD), K(P_AS), K(P_AR), K(P_EATT) * 2, K(P_EDEC) * 2};
        default: return {(float)panel.proc.value(P_LSHAPE)};
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(Colour(0xff020203));
        g.fillRoundedRectangle(r.expanded(1.0f), 4.0f);
        g.setColour(Colour(0xff050a0e));
        g.fillRoundedRectangle(r, 3.0f);
        auto in = r.reduced(6.0f, 5.0f);
        juce::Path p;
        const int N = juce::jmax(24, (int)in.getWidth());
        if (of <= WAVE2 || of == LFO) {
            const int ls = of == LFO ? (int)v[0] : -1;
            for (int i = 0; i <= N; i++) {
                const float t = (float)i / (float)N * 2.0f, ph = t - std::floor(t);
                float y;
                if (ls >= 0) {
                    static const float RN[8] = {0.6f, -0.4f, 0.9f, -0.8f, 0.2f, -0.1f, 0.75f, -0.6f};
                    y = ls == LS_REVSAW ? 1.0f - 2.0f * ph : ls == LS_SAW ? 2.0f * ph - 1.0f : ls == LS_SQUARE ? (ph < 0.5f ? 1.0f : -1.0f) : ls == LS_RANDOM ? RN[(int)(t * 4.0f) & 7] : 1.0f - 4.0f * std::abs(ph - 0.5f);
                } else {
                    const float s = v[0], tri = 1.0f - 4.0f * std::abs(ph - 0.5f), saw = 2.0f * ph - 1.0f, pul = ph < v[1] ? 1.0f : -1.0f;
                    y = s < 0.5f ? tri + (saw - tri) * s * 2.0f : saw + (pul - saw) * (s * 2.0f - 1.0f);
                }
                const juce::Point<float> q(in.getX() + in.getWidth() * (float)i / (float)N, in.getCentreY() - y * in.getHeight() * 0.44f);
                if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
            }
        } else {
            auto len = [&](int k, float trim) { return 0.05f + 0.95f * juce::jlimit(0.0f, 1.0f, v[(size_t)k] + trim); };
            const float a = len(0, v[4]), d = len(1, v[5]), s = v[2], re = len(3, v[5]), hold = 0.5f, sum = 3.5f;
            const float x0 = in.getX(), wd = in.getWidth() / sum, y0 = in.getBottom(), hh = in.getHeight();
            p.startNewSubPath(x0, y0);
            float x = x0;
            auto run = [&](float w, float from, float to, float over) {
                for (int i = 1; i <= 16; i++) { const float t = (float)i / 16.0f, e = (1.0f - std::exp(-over * t)) / (1.0f - std::exp(-over)); p.lineTo(x + w * wd * t, y0 - hh * (from + (to - from) * e)); }
                x += w * wd;
            };
            run(a, 0, 1, 1.4f);
            run(d, 1, s, 4.0f);
            run(hold, s, s, 1.0f);
            run(re, s, 0, 4.0f);
            juce::Path fill(p);
            fill.lineTo(x, y0);
            fill.closeSubPath();
            g.setColour(ICE.withAlpha(0.10f));
            g.fillPath(fill);
        }
        g.setColour(ICE.withAlpha(0.18f));
        g.strokePath(p, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved));
        g.setColour(ICE.interpolatedWith(juce::Colours::white, 0.35f));
        g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved));
        drawGlass(g, r, 3.0f);
    }
    void poll() override { auto n = values(); if (n != v) { v = n; repaint(); } }

private:
    Panel &panel;
    const Of of;
    std::vector<float> v{0, 0, 0, 0, 0, 0};
};

/* a name that changes with the effect */
class Name : public juce::Component, public Panel::Live
{
public:
    explicit Name(std::function<juce::String()> f) : get(std::move(f)) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override { print(g, shown, (float)getWidth() * 0.5f, (float)getHeight() * 0.5f, 14.0f, (float)getWidth(), 1.0f, true); }
    void poll() override { auto t = get(); if (t != shown) { shown = t; repaint(); } }

private:
    std::function<juce::String()> get;
    juce::String shown;
};

/* ------------------------------------------------------------------ the steps: roll and lane --- */
/* sixteen steps across, two octaves and a note up; under them TIE and SLEW; under those the lane: the velocity or a
 * lock, drawn with the mouse. A click sets a note, a click on it clears the step; right-click: the step's menu */
class Steps : public juce::Component, public Panel::Live
{
public:
    static constexpr float LX = 62, CW = 76, NY = 24, RH = 15, FY = NY + 25 * RH + 6, FH = 26, VY = FY + FH + 14, VH = 186;
    static constexpr float WW = LX + 16 * CW, HH = VY + VH + 2;
    explicit Steps(Panel &pn) : panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        auto &P = panel.proc;
        const int len = P.value(P_SEQLEN), now = P.stepNow.load(), low = panel.rollLow;
        auto roll = Rect(LX, NY, 16 * CW, 25 * RH);
        g.setColour(Colour(0xff030507));
        g.fillRect(roll.expanded(2.0f));
        for (int i = 0; i < 25; i++) {
            const int n = low + 24 - i;
            const bool blk = juce::MidiMessage::isMidiNoteBlack(n);
            const float y = NY + (float)i * RH;
            g.setColour(blk ? Colour(0xff080c10) : Colour(0xff10161b));
            g.fillRect(LX, y, 16 * CW, RH - 1.0f);
            /* the keys at the left */
            g.setColour(blk ? Colour(0xff1b1d1f) : Colour(0xff9ba1a5));
            g.fillRect(2.0f, y, LX - 8.0f, RH - 1.0f);
            if (n % 12 == 0 || i == 0 || i == 24) {
                g.setColour(blk ? PRINT : Colour(0xff121416));
                g.setFont(font(Face::title, 12.0f));
                g.drawText(noteName(n), Rect(4.0f, y - 1.0f, LX - 14.0f, RH + 1.0f), Justification::centredRight);
            }
        }
        for (int c = 0; c < 16; c++) {
            const int s = panel.page * 16 + c, v = P.stepMirror[s].load();
            const float x = LX + (float)c * CW;
            const bool in = s < len, play = s == now;
            print(g, juce::String(s + 1), x + CW * 0.5f, 11.0f, 14.0f, CW, in ? (c % 4 == 0 ? 1.0f : 0.65f) : 0.25f, c % 4 == 0);
            if (play) parts::bar(g, Rect(CW - 14.0f, 3.0f).withCentre({x + CW * 0.5f, 20.5f}), 1.0f, 3.0f);
            g.setColour(juce::Colours::white.withAlpha(c % 4 == 0 ? 0.20f : 0.07f));
            g.fillRect(x - 0.5f, NY, 1.0f, 25 * RH);
            if (play) { g.setColour(ICE.withAlpha(0.08f)); g.fillRect(x, NY, CW, 25 * RH); }
            /* the note (a tie draws on from the step it holds) */
            int src = s;
            while (src > 0 && P.stepMirror[src].load() == ST_TIE) src--;
            const int nt = v == ST_TIE ? P.stepMirror[src].load() : v;
            if (nt >= 0) {
                const int row = low + 24 - nt;
                const float vel = (float)P.velMirror[src].load() / 127.0f;
                const bool nextTies = c < 15 && P.stepMirror[s + 1].load() == ST_TIE;
                const bool nextHolds = P.slewMirror[(s + 1) % juce::jmax(1, len)].load() && P.stepMirror[(s + 1) % juce::jmax(1, len)].load() >= 0;
                const bool marked = panel.sel[src];
                const float x0 = x + (v == ST_TIE ? 0.0f : 3.0f), x1 = nextTies ? x + CW : juce::jmax(x0 + 9.0f, endX(c, s, nextHolds));
                if (row >= 0 && row < 25) {
                    auto b = Rect(x0, NY + (float)row * RH + 1.0f, x1 - x0, RH - 3.0f);
                    if (play) { g.setColour(ICE.withAlpha(0.25f)); g.fillRoundedRectangle(b.expanded(3.0f), 5.0f); }
                    g.setColour((play ? ICE.interpolatedWith(juce::Colours::white, 0.6f) : ICE.interpolatedWith(Colour(0xff164a63), 0.75f - 0.75f * vel)).withAlpha(in ? 1.0f : 0.3f));
                    g.fillRoundedRectangle(b, 2.5f);
                    if (marked) { g.setColour(juce::Colours::white.withAlpha(in ? 0.95f : 0.4f)); g.drawRoundedRectangle(b.expanded(0.6f), 3.0f, 1.8f); }
                    if (!nextTies && b.getWidth() > 14.0f) {                /* (its end: a grip) */
                        g.setColour(Colour(0xff04141c).withAlpha(0.55f));
                        g.fillRect(b.getRight() - 5.0f, b.getY() + 2.5f, 1.4f, b.getHeight() - 5.0f);
                    }
                } else {                                                    /* (above or below what is shown: an arrow) */
                    juce::Path a;
                    const float ay = row < 0 ? NY + 5.0f : NY + 25 * RH - 5.0f, dir = row < 0 ? -1.0f : 1.0f, ax = x + CW * 0.5f;
                    a.addTriangle(ax - 6, ay - 4 * dir, ax + 6, ay - 4 * dir, ax, ay + 4 * dir);
                    g.setColour(ICE.withAlpha(0.8f));
                    g.fillPath(a);
                }
                if (P.slewMirror[s].load() && v >= 0 && s > 0) {
                    juce::Graphics::ScopedSaveState clip(g);
                    g.reduceClipRegion(roll.toNearestInt());            /* (a slew: the line in from the note before) */
                    int q = s - 1;
                    while (q > 0 && P.stepMirror[q].load() == ST_TIE) q--;
                    const int pn = P.stepMirror[q].load();
                    if (pn >= 0 && c > 0) {
                        g.setColour(ICE.withAlpha(0.8f));
                        g.drawLine(x - 8.0f, NY + ((float)(low + 24 - pn) + 0.45f) * RH, x + 5.0f, NY + ((float)row + 0.45f) * RH, 2.0f);
                    }
                }
            }
            if (!in) { g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillRect(x, NY, CW, 25 * RH); }
            /* TIE, SLEW */
            auto flag = [&](Rect b, const char *t, bool on) {
                if (on) {                                                    /* (lit from inside: brightest in the middle) */
                    const float al = in ? 1.0f : 0.35f;
                    juce::ColourGradient m(ICE.interpolatedWith(juce::Colours::white, 0.6f).withAlpha(al), b.getCentreX(), b.getCentreY(), ICE.interpolatedWith(Colour(0xff1b6d94), 0.55f).withAlpha(al), b.getX() - 2.0f, b.getY(), true);
                    g.setGradientFill(m);
                } else g.setColour(Colour(0xff15181a));
                g.fillRoundedRectangle(b, 3.0f);
                g.setColour(on ? juce::Colours::white.withAlpha(0.4f) : juce::Colours::white.withAlpha(0.14f));
                g.drawRoundedRectangle(b.reduced(0.4f), 3.0f, 0.8f);
                g.setColour(on ? Colour(0xff04141c) : PRINT.withAlpha(in ? 0.75f : 0.3f));
                g.setFont(font(Face::title, 11.5f));
                g.drawText(t, b, Justification::centred);
            };
            flag(tieBox(c), "TIE", v == ST_TIE);
            flag(slewBox(c), "SLEW", P.slewMirror[s].load() != 0);
            /* the lane */
            auto bx = Rect(x + 3.0f, VY, CW - 6.0f, VH);
            g.setColour(Colour(0xff05080a));
            g.fillRoundedRectangle(bx, 3.0f);
            const float lv = laneValue(s);
            if (lv >= 0.0f) {
                const float barA = !in ? 0.25f : panel.lane == 0 && v < 0 ? 0.30f : 0.85f;   /* (no note: nothing it would hit) */
                auto fb = bx.withTrimmedTop(VH * (1.0f - lv)).reduced(3.0f, 2.0f);
                g.setGradientFill(juce::ColourGradient(ICE.withAlpha(barA), 0, bx.getY(), Colour(0xff10506e).withAlpha(barA), 0, bx.getBottom(), false));
                g.fillRoundedRectangle(fb, 2.0f);
                g.setColour(juce::Colours::white.withAlpha(in ? 0.85f : 0.3f));
                g.fillRect(fb.withHeight(2.0f));
{
                const bool inside = lv > 0.82f;                              /* (on the light bar: dark) */
                const juce::String t = panel.lane == 0 ? juce::String(P.velMirror[s].load()) : juce::String(juce::roundToInt(lv * 100.0f)) + " %";
                g.setColour(inside ? Colour(0xff031018).withAlpha(in ? 0.95f : 0.6f) : PRINT.withAlpha(in ? 0.95f : 0.35f));
                g.setFont(font(Face::title, 13.0f));
                g.drawText(t, Rect(CW, 18.0f).withCentre({x + CW * 0.5f, inside ? fb.getY() + 14.0f : fb.getY() - 10.0f}), Justification::centred);
                }
            } else
                print(g, "-", x + CW * 0.5f, VY + VH * 0.5f, 14.0f, CW, 0.3f);
        }
        if (mode == 4 && !box.isEmpty()) {                                  /* the frame that marks */
            g.setColour(ICE.withAlpha(0.12f));
            g.fillRect(box);
            g.setColour(juce::Colours::white.withAlpha(0.8f));
            g.drawRect(box, 1.2f);
        }
    }
    void poll() override
    {
        auto &P = panel.proc;
        const int now = P.stepNow.load();
        if (const int pr = P.getCurrentProgram(); pr != fitted) {             /* (another program: the roll goes where its notes are) */
            fitted = pr;
            panel.mark(false);
            int lo = 127, hi = 0;
            for (int s = 0; s < P.value(P_SEQLEN); s++) if (const int v = P.stepMirror[s].load(); v >= 0) { lo = juce::jmin(lo, v); hi = juce::jmax(hi, v); }
            if (lo <= hi) panel.rollLow = juce::jlimit(0, 103, hi - lo > 22 ? lo - 1 : (lo + hi) / 2 - 12);
        }
        if (panel.follow && now >= 0 && now / 16 != panel.page && (P.seqOn.load() || P.recOn.load())) panel.page = now / 16;
        juce::uint32 h = 2166136261u;
        auto mix = [&h](int v) { h = (h ^ (juce::uint32)v) * 16777619u; };
        for (int s = panel.page * 16; s < panel.page * 16 + 16; s++) { mix(P.stepMirror[s].load()); mix(P.velMirror[s].load()); mix(P.slewMirror[s].load()); mix(P.lenMirror[s].load()); mix(panel.sel[s]); if (panel.lane > 0) mix(P.lockMirror[panel.lane - 1][s].load()); }
        mix(panel.page); mix(panel.lane); mix(panel.rollLow); mix(P.value(P_SEQLEN)); mix(P.value(P_GATELEN)); mix(now);
        if (h != shown) { shown = h; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        const int c = col(e.position.x), s = panel.page * 16 + c;
        mode = 0;
        if (c < 0) return;
        const int ed = edgeAt(e.position), hit = ed >= 0 ? ed : noteAt(e.position);
        if (e.mods.isCommandDown()) {                                       /* Ctrl: marks - a note, a frame round many, on nothing all of them */
            const bool roll = e.position.y >= NY && e.position.y < FY - 4.0f;
            if (noteAt(e.position) >= 0) { const int h = noteAt(e.position); panel.sel[h] = !panel.sel[h]; saySel(); }
            else if (roll) { mode = 4; boxAt = e.position; box = {}; }
            return;
        }
        if (e.mods.isPopupMenu()) { menu(s); return; }
        auto &P = panel.proc;
        if (tieBox(c).contains(e.position)) { P.setStep(s, P.stepMirror[s].load() == ST_TIE ? ST_REST : ST_TIE); return; }
        if (slewBox(c).contains(e.position)) { P.setStepSlew(s, !P.slewMirror[s].load()); return; }
        if (e.position.y >= VY) { mode = 2; lane(e.position); return; }
        const int n = row(e.position.y);
        if (n < 0) return;
        if (ed >= 0) {                                                       /* a note's end: longer, shorter - with it all that are marked */
            mode = 5;
            downAt = ed;
            if (!panel.sel[ed]) panel.mark(false);
            keep();
            return;
        }
        if (hit >= 0 && panel.sel[hit]) { mode = 6; downAt = hit; downN = n; moved = false; keep(); return; }   /* a marked note: all of them up and down */
        panel.mark(false);
        if (hit >= 0 && hit != s) { mode = 0; return; }                      /* (the tail of a longer note) */
        if (P.stepMirror[s].load() == n) { mode = 3; downAt = s; downN = n; return; }   /* (let go without moving: cleared) */
        mode = 1;
        set(s, n);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (mode == 0) return;
        if (mode == 2) { lane(e.position); return; }
        if (mode == 4) {
            box = Rect(boxAt, e.position).getIntersection(Rect(LX, NY, 16 * CW, 25 * RH));
            for (int c = 0; c < 16; c++) {
                const int s = panel.page * 16 + c, v = panel.proc.stepMirror[s].load();
                if (v >= 0) panel.sel[s] = box.intersects(Rect(LX + (float)c * CW + 3.0f, NY + (float)(panel.rollLow + 24 - v) * RH, CW - 9.0f, RH - 1.0f));
            }
            repaint();
            return;
        }
        if (mode == 5) { stretch(e.position.x); return; }
        if (mode == 6) {
            const int n = row(juce::jlimit(NY + 1.0f, NY + 25 * RH - 1.0f, e.position.y));
            int d = n - downN;
            for (int s = 0; s < NSTEP; s++) if (panel.sel[s] && was[s] >= 0) d = juce::jlimit(-was[s], 127 - was[s], d);
            if (d) moved = true;
            for (int s = 0; s < NSTEP; s++) if (panel.sel[s] && was[s] >= 0 && panel.proc.stepMirror[s].load() != was[s] + d) panel.proc.setStep(s, was[s] + d);
            if (moved) panel.say("MOVED  " + juce::String(d > 0 ? "+" : "") + juce::String(d));
            return;
        }
        const int c = col(e.position.x), n = row(e.position.y);
        if (c < 0 || n < 0) return;
        const int s = panel.page * 16 + c;
        if (mode == 3) { if (s == downAt && n == downN) return; mode = 1; if (s != downAt) { mode = 0; return; } }
        if (panel.proc.stepMirror[s].load() != n) set(s, n);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (mode == 4) {
            if (box.getWidth() < 4.0f && box.getHeight() < 4.0f) panel.mark(panel.selCount() == 0);
            box = {};
            saySel();
            repaint();
        }
        if (mode == 6 && !moved) panel.mark(false);
        if (mode == 3) { panel.proc.setStep(downAt, ST_REST); panel.proc.setStepLen(downAt, 0); panel.say("STEP " + juce::String(downAt + 1) + "  REST"); }
        mode = 0;
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override               /* (a lane's bar: velocity back to 100, a lock off) */
    {
        const int c = col(e.position.x);
        if (c < 0 || e.position.y < VY || e.mods.isPopupMenu()) return;
        const int s = panel.page * 16 + c;
        if (panel.lane == 0) panel.proc.setStepVel(s, 100); else panel.proc.setStepLock(panel.lane - 1, s, LOCK_OFF);
        mode = 0;
    }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override
    {
        const int n = swtd::wheelSteps(this, w);
        if (n && e.position.y < FY) panel.rollLow = juce::jlimit(0, 103, panel.rollLow + n);
    }
    void mouseMove(const juce::MouseEvent &e) override { setMouseCursor(edgeAt(e.position) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
    void mouseExit(const juce::MouseEvent &) override { setMouseCursor(juce::MouseCursor::NormalCursor); }
    swtd::Found tip() const { swtd::Found f; f.label = "STEPS"; return f; }

private:
    Panel &panel;
    juce::uint32 shown = 0;
    int mode = 0, downAt = 0, downN = 0, fitted = -1;                       /* (mode 1 draw, 2 the lane, 3 a click on a note, 4 the frame, 5 a length, 6 marked ones moved) */
    bool moved = false;
    juce::Point<float> boxAt;
    Rect box;
    int was[NSTEP] = {};
    double wasLen[NSTEP] = {};
    void keep() { for (int s = 0; s < NSTEP; s++) { was[s] = panel.proc.stepMirror[s].load(); wasLen[s] = was[s] >= 0 ? panel.noteLen(s) : 0.0; } }
    void saySel() { const int n = panel.selCount(); panel.say(n ? juce::String(n) + (n == 1 ? " NOTE MARKED" : " NOTES MARKED") : juce::String("NOTHING MARKED")); }
    /* where a note ends that sounds last in column c */
    float endX(int c, int s, bool holds) const
    {
        const int ln = panel.proc.lenMirror[s].load();
        const float f = ln > 0 ? (float)ln * 0.01f : holds ? 1.0f : 0.05f + 0.95f * (float)panel.proc.value(P_GATELEN) * 0.001f;
        return LX + (float)c * CW + (ln >= LEN_OVER ? CW + 9.0f : 3.0f + f * (CW - 6.0f));
    }
    int source(int s) const { while (s > 0 && panel.proc.stepMirror[s].load() == ST_TIE) s--; return panel.proc.stepMirror[s].load() >= 0 ? s : -1; }
    /* the note (its first step) under the mouse, -1 none */
    int noteAt(juce::Point<float> p) const
    {
        const int c = col(p.x), n = row(p.y);
        if (c < 0 || n < 0) return -1;
        const int src = source(panel.page * 16 + c);
        return src >= 0 && panel.proc.stepMirror[src].load() == n ? src : -1;
    }
    /* the note whose end is there (its first step), -1 none */
    int edgeAt(juce::Point<float> p) const
    {
        const int n = row(p.y), at = col(p.x);
        if (n < 0 || at < 0) return -1;
        for (int c = at; c >= juce::jmax(0, at - 1); c--) {
            const int s = panel.page * 16 + c, src = source(s), len = juce::jmax(1, panel.proc.value(P_SEQLEN));
            if (src < 0 || panel.proc.stepMirror[src].load() != n) continue;
            if (s + 1 < NSTEP && panel.proc.stepMirror[s + 1].load() == ST_TIE) continue;
            const int nx = (s + 1) % len;
            const float x = juce::jmax(LX + (float)c * CW + 12.0f, endX(c, s, panel.proc.slewMirror[nx].load() && panel.proc.stepMirror[nx].load() >= 0));
            const float in = juce::jmin(13.0f, (x - LX - (float)c * CW) * 0.5f);
            if (p.x >= x - in && p.x <= x + 5.0f) return src;
        }
        return -1;
    }
    void stretch(float mx)
    {
        const double x = (mx - LX) / CW + panel.page * 16, want = juce::jmax(0.1, x - downAt), d = want - wasLen[downAt];
        for (int s = 0; s < NSTEP; s++)
            if (was[s] >= 0 && (s == downAt || panel.sel[s])) panel.setNoteLen(s, wasLen[s] + d);
        const double l = panel.noteLen(downAt);
        const bool over = l > panel.noteRoom(downAt) + 0.01;
        panel.say(over ? juce::String(panel.proc.value(P_GLON) ? "INTO THE NEXT: GLIDES" : "INTO THE NEXT (GLIDE IS OFF)") : "LENGTH " + juce::String(l, 2) + " STEPS");
    }
    static Rect tieBox(int c) { return Rect(LX + (float)c * CW + 3.0f, FY, 33.0f, FH); }
    static Rect slewBox(int c) { return Rect(LX + (float)c * CW + 38.0f, FY, 36.0f, FH); }
    static int col(float x) { const int c = (int)std::floor((x - LX) / CW); return c < 0 || c > 15 ? -1 : c; }
    int row(float y) const { const int i = (int)std::floor((y - NY) / RH); return i < 0 || i > 24 ? -1 : juce::jlimit(0, 127, panel.rollLow + 24 - i); }
    float laneValue(int s) const
    {
        if (panel.lane == 0) return (float)panel.proc.velMirror[s].load() / 127.0f;
        const int v = panel.proc.lockMirror[panel.lane - 1][s].load();
        return v < 0 ? -1.0f : (float)v * 0.001f;
    }
    void set(int s, int n) { panel.proc.setStep(s, n); panel.say("STEP " + juce::String(s + 1) + "  " + noteName(n)); }
    void lane(juce::Point<float> p)
    {
        const int c = col(p.x);
        if (c < 0) return;
        const int s = panel.page * 16 + c;
        const float t = juce::jlimit(0.0f, 1.0f, 1.0f - (p.y - VY) / VH);
        for (int i = 0; i < NSTEP; i++) {                                    /* (a marked one: all of them) */
            if (i != s && !(panel.sel[s] && panel.sel[i])) continue;
            if (panel.lane == 0) panel.proc.setStepVel(i, juce::jmax(1, juce::roundToInt(t * 127.0f)));
            else panel.proc.setStepLock(panel.lane - 1, i, juce::roundToInt(t * 1000.0f));
        }
    }
    void menu(int s)
    {
        juce::PopupMenu m;
        m.addSectionHeader("STEP " + juce::String(s + 1));
        m.addItem(1, "Rest");
        m.addItem(2, "Tie (the note before rings on)");
        m.addItem(3, "Slew (slide in from the note before)", true, panel.proc.slewMirror[s].load() != 0);
        m.addItem(4, "Clear this step's locks");
        m.addSeparator();
        m.addItem(10, "Mark all notes");
        const int nsel = panel.selCount();
        const juce::String who = nsel ? (nsel == 1 ? juce::String("The marked note") : "The " + juce::String(nsel) + " marked notes") : juce::String("This note");
        const bool can = nsel > 0 || source(s) >= 0;
        juce::PopupMenu l;
        l.addItem(20, "Into the next note (GLIDE slides)");
        l.addItem(21, "Up to the next note");
        l.addItem(22, "One step");
        l.addItem(23, "Half a step");
        l.addItem(24, "As GATE LENGTH says");
        m.addSubMenu(who + ": length", l, can);
        m.addItem(11, who + ": delete", can);
        m.addSeparator();
        m.addItem(5, "The sequence ends here (" + juce::String(s + 1) + " steps)");
        juce::Component::SafePointer<Steps> self(this);
        m.setLookAndFeel(&getLookAndFeel());
        m.showMenuAsync(juce::PopupMenu::Options(), [self, s](int r) {
            if (!self) return;
            auto &P = self->panel.proc;
            if (r == 1) P.setStep(s, ST_REST);
            else if (r == 2) P.setStep(s, ST_TIE);
            else if (r == 3) P.setStepSlew(s, !P.slewMirror[s].load());
            else if (r == 4) for (int k = 0; k < NLOCK; k++) P.setStepLock(k, s, LOCK_OFF);
            else if (r == 5) P.setValue(P_SEQLEN, s + 1);
            else if (r == 10) { self->panel.mark(true); self->saySel(); }
            else if (r == 11 || r >= 20) {
                const bool many = self->panel.selCount() > 0;
                for (int i = 0; i < NSTEP; i++) {
                    if (P.stepMirror[i].load() < 0 || !(many ? self->panel.sel[i] : i == self->source(s))) continue;
                    const int room = self->panel.noteRoom(i);
                    if (r == 11) { self->panel.setNoteLen(i, 0.5); P.setStep(i, ST_REST); P.setStepLen(i, 0); }
                    else if (r == 24) { self->panel.setNoteLen(i, 0.5); P.setStepLen(i, 0); }
                    else self->panel.setNoteLen(i, r == 20 ? room + 0.1 : r == 21 ? (double)room : r == 22 ? 1.0 : 0.5);
                }
                if (r == 11) self->panel.mark(false);
            }
        });
    }
};

/* the places both the parts and the print go by */
struct KnobAt { int p; float x, y, d; const char *name; bool bright; };
const KnobAt PANEL_KNOBS[] = {{P_CUT, 305, 325, 62, "CUTOFF", true}, {P_RES, 458, 325, 62, "RES", true}, {P_HCUT, 611, 325, 62, "CUTOFF", true},
                              {P_EATT, 842, 325, 62, "ATTACK", true}, {P_EDEC, 994, 325, 62, "DECAY/REL", true}, {P_LFREQ, 1145, 325, 62, "", true}, {P_MVOL, 1145, 166, 62, "VOLUME", false}};
struct Sec { const char *name; float x0, x1; int row; };
constexpr float RY[4] = {84, 284, 484, 684}, RH_ = 176;
const Sec SOUND[] = {{"OSCILLATOR 1", 44, 348, 0}, {"OSCILLATOR 2", 362, 742, 0}, {"MIXER", 756, 1146, 0}, {"GLIDE", 1160, 1356, 0},
                     {"LOW-PASS", 44, 256, 1}, {"HIGH-PASS", 270, 482, 1}, {"FILTER ENVELOPE", 496, 946, 1}, {"AMP ENVELOPE", 960, 1356, 1},
                     {"LFO", 44, 424, 2}, {"MODULATION", 438, 740, 2}, {"SLIDER", 754, 1156, 2}, {"AFTERTOUCH", 1170, 1356, 2},
                     {"FX 1", 44, 304, 3}, {"FX 2", 318, 578, 3}, {"KEYS", 592, 760, 3}, {"ARP / CLOCK", 774, 1112, 3}, {"MASTER", 1126, 1356, 3}};
constexpr float KY = 52, NYL = 84, LY2 = 128;                              /* (in a section: the knobs, their names, the lower line) */
struct SKnob { int p; float x; int row; const char *name; float d = 44, y = KY; };
const SKnob SOUND_KNOBS[] = {
    {P_O1FREQ, 96, 0, "FREQ"}, {P_O1SHAPE, 196, 0, "SHAPE"}, {P_O1PW, 296, 0, "WIDTH"},
    {P_O2FREQ, 412, 0, "FREQ"}, {P_O2FINE, 505, 0, "FINE"}, {P_O2SHAPE, 599, 0, "SHAPE"}, {P_O2PW, 692, 0, "WIDTH"},
    {P_MIX1, 802, 0, "OSC 1", 52, 76}, {P_MIX2, 877, 0, "OSC 2", 52, 76}, {P_SUB, 952, 0, "SUB", 52, 76}, {P_NOISE, 1027, 0, "NOISE", 52, 76}, {P_SLOP, 1100, 0, "SLOP", 40, 76},
    {P_GLIDE, 1258, 0, "RATE"},
    {P_CUT, 100, 1, "CUTOFF", 52}, {P_RES, 200, 1, "RES", 52}, {P_HCUT, 326, 1, "CUTOFF", 52}, {P_HRES, 426, 1, "RES", 52},
    {P_LPAMT, 540, 1, "LPF AMT"}, {P_HPAMT, 615, 1, "HPF AMT"}, {P_FA, 690, 1, "ATTACK"}, {P_FD, 762, 1, "DECAY"}, {P_FS, 834, 1, "SUSTAIN"}, {P_FR, 906, 1, "RELEASE"},
    {P_AAMT, 1006, 1, "AMOUNT"}, {P_AA, 1084, 1, "ATTACK"}, {P_AD, 1159, 1, "DECAY"}, {P_AS, 1234, 1, "SUSTAIN"}, {P_AR, 1309, 1, "RELEASE"},
    {P_LFREQ, 92, 2, "FREQ"}, {P_LAMT, 172, 2, "AMOUNT"}, {P_PMFENV, 524, 2, "FILTER ENV"}, {P_PMOSC2, 654, 2, "OSC 2"},
    {P_S_O1, 786, 2, "OSC 1", 38}, {P_S_O2, 842, 2, "OSC 2", 38}, {P_S_LP, 898, 2, "LPF", 38}, {P_S_HP, 954, 2, "HPF", 38}, {P_S_LFO, 1010, 2, "LFO", 38}, {P_S_FX1, 1066, 2, "FX 1", 38}, {P_S_FX2, 1122, 2, "FX 2", 38},
    {P_ATAMT, 1263, 2, "AMOUNT", 38, 41},
    {P_FX1MIX, 92, 3, "MIX"}, {P_FX1P1, 174, 3, ""}, {P_FX1P2, 256, 3, ""}, {P_FX2MIX, 366, 3, "MIX"}, {P_FX2P1, 448, 3, ""}, {P_FX2P2, 530, 3, ""},
    {P_GATELEN, 822, 3, "GATE"}, {P_TEMPO, 900, 3, "BPM"}, {P_MTUNE, 1168, 3, "TUNE"}, {P_MVOL, 1314, 3, "VOLUME"}};
constexpr float SX = 78, SY = 104, LOWY = 806;                             /* (SEQ: the steps' corner, the lower row) */
} // namespace

/* ------------------------------------------------- the roll: what is marked, how long notes are --- */
int Panel::selCount() const { int n = 0; for (int s = 0; s < NSTEP; s++) n += sel[s] && proc.stepMirror[s].load() >= 0; return n; }
void Panel::mark(bool on) { for (int s = 0; s < NSTEP; s++) sel[s] = on && s < proc.value(P_SEQLEN) && proc.stepMirror[s].load() >= 0; }
int Panel::noteRoom(int s) const
{
    const int len = juce::jmax(proc.value(P_SEQLEN), s + 1);
    int n = 1;
    while (s + n < len && proc.stepMirror[s + n].load() < 0) n++;
    return n;
}
double Panel::noteLen(int s) const
{
    int e = s;
    while (e + 1 < NSTEP && proc.stepMirror[e + 1].load() == ST_TIE) e++;
    const int ln = proc.lenMirror[e].load();
    return (double)(e - s) + (ln > 0 ? ln * 0.01 : 0.05 + 0.95 * proc.value(P_GATELEN) * 0.001);
}
void Panel::setNoteLen(int s, double steps)
{
    const int room = noteRoom(s), len = juce::jmax(proc.value(P_SEQLEN), s + 1);
    const bool nextIs = proc.stepMirror[(s + room) % len].load() >= 0 && room < len;
    const bool over = nextIs && steps > room + 0.04;
    const double l = juce::jlimit(0.1, (double)room, steps);
    const int whole = juce::jmin(room - 1, (int)std::ceil(l - 0.025) - 1);   /* (the ties after it) */
    auto put = [this](int i, int v, int ln) {
        if (proc.stepMirror[i].load() != v) proc.setStep(i, v);
        if (proc.lenMirror[i].load() != ln) proc.setStepLen(i, ln);
    };
    const int part = over ? LEN_OVER : juce::jlimit(5, 100, 5 * juce::roundToInt((l - juce::jmax(0, whole)) * 20.0));
    for (int i = 0; i < room; i++) {
        const int at = s + i, v = proc.stepMirror[at].load();
        if (i <= whole) put(at, i ? ST_TIE : v, i == whole ? part : 0);
        else if (v == ST_TIE) put(at, ST_REST, 0);
    }
}
void Panel::legato()
{
    const bool many = selCount() > 0;
    int n = 0, bound = 0;
    auto each = [&](auto f) { for (int s = 0; s < proc.value(P_SEQLEN); s++) if (proc.stepMirror[s].load() >= 0 && (!many || sel[s])) f(s); };
    each([&](int s) { n++; bound += noteLen(s) > noteRoom(s) + 0.01; });
    if (n == 0) { say("NO NOTES"); return; }
    const bool off = bound >= juce::jmax(1, n - 1);                           /* (the last one may have none after it) */
    each([&](int s) { if (off) { setNoteLen(s, 0.5); proc.setStepLen(s, 0); } else setNoteLen(s, noteRoom(s) + 0.1); });
    say(off ? "LENGTHS: AS GATE" : proc.value(P_GLON) ? "LEGATO: GLIDES" : "LEGATO (GLIDE IS OFF)");
}

/* ============================================================================ the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addChildComponent(raw);
    groups.push_back({raw, building});
    if (auto *l = dynamic_cast<Live *>(raw)) live.push_back({l, building});
    parts.push_back(std::move(c));
    return raw;
}

Panel::Ar5chPanel(Ar5chProcessor &p) : proc(p)
{
    setOpaque(true);
    rvui::setTheme(9);
    setLookAndFeel(&look);
    buildTop();
    buildPanel();
    buildSound();
    buildSeq();
    setView(proc.uiView.load());
    startTimerHz(30);
}
Panel::~Ar5chPanel()
{
    stopTimer();
    if (dialog) dialog->exitModalState(0);
    delete dialog.getComponent();
    parts.clear();
    setLookAndFeel(nullptr);
}

void Panel::setView(int v)
{
    view = juce::jlimit(0, (int)NVIEW - 1, v);
    proc.uiView = view;
    for (auto &l : live) if (l.second < 0 || l.second == view) l.first->poll();
    for (auto &c : groups) c.first->setVisible(c.second < 0 || c.second == view);
    repaint();
    if (onView) onView();
}
void Panel::redrawPanel()
{
    for (auto &b : background) b = juce::Image();
    repaint();
}
void Panel::touch(int p) { if (p >= 0 && p < NPARAM) { cur = p; curAt = nowMs(); messageAt = -1e9; } }
void Panel::say(const juce::String &m) { message = m; messageAt = nowMs(); }
bool Panel::saying() const { return nowMs() - messageAt < 2200.0; }
void Panel::stepProgram(int d)
{
    const int n = proc.programCount();
    if (n > 0) proc.setCurrentProgram(((proc.getCurrentProgram() + d) % n + n) % n);
}
void Panel::stepParam(int d, bool category)
{
    if (category) { const int n = (int)std::size(CATS); touch(CATS[((catOf(cur) + d) % n + n) % n].first); }
    else touch(((cur + d) % NPARAM + NPARAM) % NPARAM);
}
void Panel::stepValue(int d)
{
    const int range = PARAMS[cur].hi - PARAMS[cur].lo;
    const int v = juce::jlimit(PARAMS[cur].lo, PARAMS[cur].hi, proc.value(cur) + d * (range > 200 ? 10 : 1));
    if (v != proc.value(cur)) proc.setValue(cur, v);
    touch(cur);
}
/* CLOCK turned (or tapped): the internal clock takes over, from the tempo that was running */
void Panel::turnClock(int d)
{
    if (shift) {
        proc.setValue(P_DIV, juce::jlimit(0, (int)NTIMEDIV - 1, proc.value(P_DIV) + d));
        touch(P_DIV);
        return;
    }
    const int from = proc.value(P_INTCLOCK) ? proc.value(P_TEMPO) : juce::roundToInt(proc.bpmNow.load());
    proc.setValue(P_TEMPO, from + d);
    if (!proc.value(P_INTCLOCK)) proc.setValue(P_INTCLOCK, 1);
    touch(P_TEMPO);
}
void Panel::tap()
{
    const double t = nowMs();
    if (!taps.empty() && t - taps.back() > 2200.0) taps.clear();
    taps.push_back(t);
    if (taps.size() > 6) taps.erase(taps.begin());
    if (taps.size() < 3) { say(taps.size() == 1 ? "TAP..." : "TAP TAP..."); return; }
    const double ms = (taps.back() - taps.front()) / (double)(taps.size() - 1);
    proc.setValue(P_TEMPO, juce::jlimit(30, 250, juce::roundToInt(60000.0 / ms)));
    if (!proc.value(P_INTCLOCK)) proc.setValue(P_INTCLOCK, 1);
    touch(P_TEMPO);
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("AR5CH");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, "F" + juce::String(i + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - NFACTORY, [this](juce::PopupMenu &t, int u) {
        const int i = NFACTORY + u;
        t.addItem(i + 1, "U" + juce::String(u + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty()) m.addItem(-1, "(SAVE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(-2, "Save the sound...");
    juce::Component::SafePointer<Panel> self(this);
    m.setLookAndFeel(&look);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self](int r) {
        if (!self) return;
        if (r > 0) self->proc.setCurrentProgram(r - 1);
        else if (r == -2) self->writeDialog();
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("SAVE", "Keep the sound and its sequence as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, Ar5chProcessor::programFolder(), ".ar5ch", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1)
                               if (pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self) >= 0)
                                   self->say("SAVED");
                       }),
                       true);
}

/* --------------------------------------------------------------------- what stands where --- */
void Panel::buildTop()
{
    building = -1;
    auto top = [&](const char *t, float x, float w, std::function<void()> f, std::function<bool()> lit = {}) {
        auto *b = add<TopKey>(t, std::move(f), std::move(lit));
        b->setBounds(Rect(x, 10, w, 30).toNearestInt());
        return b;
    };
    const char *vn[3] = {"PANEL", "SOUND", "SEQ"};
    for (int v = 0; v < 3; v++) top(vn[v], 40.0f + 88.0f * (float)v, 84, [this, v] { setView(v); }, [this, v] { return view == v; })->tipLabel = "VIEW " + juce::String(vn[v]);
    top("<", 486, 32, [this] { stepProgram(-1); })->tipLabel = "PROGRAM BACK";
    auto *n = top("PROGRAM", 522, 300, [] {});
    n->click = [this, n] { programMenu(n->getScreenBounds()); };
    n->label = [this]() -> juce::String {                                  /* (SOUND and SEQ have no display: what is touched shows here) */
        if (view != V_PANEL && saying()) return message;
        if (view != V_PANEL && nowMs() - curAt < 1800.0) return nameOf(proc, cur) + "   " + text(proc, cur);
        return proc.programName() + (proc.edited() ? " *" : "");
    };
    top(">", 826, 32, [this] { stepProgram(1); })->tipLabel = "PROGRAM NEXT";
    top("SAVE", 866, 70, [this] { writeDialog(); });
    auto *ph = top("PHONE", 1196, 78, [] {});
    ph->click = [this, ph] { proc.remote.showPanel(*this, ph->getBounds()); };
}

void Panel::buildPanel()
{
    building = V_PANEL;
    juce::uint32 seed = 0x51ED;
    auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return seed >> 3; };
    for (auto &k : PANEL_KNOBS) {
        auto *c = add<Knob>(*this, proc.param(k.p), k.p, k.d, k.bright, next());
        c->setBounds(Knob::boundsAt(k.x, k.y, k.d).toNearestInt());
        if (k.p == P_LFREQ) c->alt = P_LAMT;
    }
    auto endless = [&](float x, float y, const char *tip, std::function<void(int)> f) {
        auto *c = add<Knob>(*this, nullptr, -1, 62.0f, false, next());
        c->setBounds(Knob::boundsAt(x, y, 62).toNearestInt());
        c->label = tip;
        c->onStep = std::move(f);
        return c;
    };
    endless(305, 166, "PROGRAM", [this](int d) { stepProgram(shift ? d * 10 : d); });
    endless(534, 166, "PARAM", [this](int d) { stepParam(d, shift); });
    endless(917, 166, "VALUE", [this](int d) { stepValue(d); });
    endless(1147, 480, "CLOCK", [this](int d) { turnClock(d); })->menuP = P_TEMPO;
    add<Oled>(*this)->setBounds(616, 102, 222, 132);
    auto key = [&](const char *t, float x, float y, Key::Icon i = Key::NONE) {
        auto *k = add<Key>(*this, t, next(), i);
        k->setBounds(Key::boundsAt(x, y, 74, 38).toNearestInt());
        return k;
    };
    auto cmd = [this](int b) { proc.command(Proc::C_BUTTON, b); };
    key("SHIFT", 138, 139)->does([this] { shift = !shift; }, [this] { return shift ? 1.0f : 0.0f; });
    key("EDIT", 138, 199)->does([this] { if (shift) { shift = false; writeDialog(); } else setView(V_SOUND); });
    key("LATCH", 138, 310)->of(P_LATCH);
    key("FX", 1285, 318, Key::DASH)->of(P_FXON);
    key("DOWN", 307, 478)->does([this] { if (shift) semitone = juce::jmax(-12, semitone - 1); else octave = juce::jmax(-4, octave - 1); say("PADS FROM " + noteName(48 + 12 * octave + semitone)); },
                                [this] { return octave * 12 + semitone < 0 ? 1.0f : 0.0f; })->tipped("OCTAVE DOWN");
    key("UP", 433, 478)->does([this] { if (shift) semitone = juce::jmin(12, semitone + 1); else octave = juce::jmin(4, octave + 1); say("PADS FROM " + noteName(48 + 12 * octave + semitone)); },
                              [this] { return octave * 12 + semitone > 0 ? 1.0f : 0.0f; })->tipped("OCTAVE UP");
    key("REC", 601, 478, Key::REC)->does([cmd] { cmd(Engine::B_REC); }, [this] { return proc.recOn.load() ? 1.0f : 0.0f; })->tipped("SEQUENCER RECORD");
    key("PLAY", 726, 478, Key::PLAY)->does([this, cmd] {
        if (!shift) { cmd(Engine::B_PLAY); return; }
        proc.seqLock = !proc.seqLock.load();
        say(proc.seqLock.load() ? "LOCK SEQ  ON" : "LOCK SEQ  OFF");
        shift = false;
    }, [this] { const bool on = proc.seqOn.load(); return !on ? (proc.seqWait.load() ? 0.3f : 0.0f) : proc.seqLock.load() && proc.beat.load() > 0.5f ? 0.25f : 1.0f; })->tipped("SEQUENCER PLAY");
    auto *hold = key("HOLD", 868, 478);
    hold->does([this, cmd] {
        if (proc.recOn.load()) { cmd(shift ? Engine::B_SLEW : Engine::B_TIE); shift = false; return; }
        proc.setValue(P_HOLD, proc.value(P_HOLD) ? 0 : 1);
        touch(P_HOLD);
    }, [this] { return proc.value(P_HOLD) && !proc.recOn.load() ? 1.0f : 0.0f; })->tipped("HOLD");
    hold->q = proc.param(P_HOLD);
    hold->label = [this] { return juce::String(proc.recOn.load() ? (shift ? "SLEW" : "TIE") : "HOLD"); };
    auto *arp = key("ARP", 993, 478);
    arp->does([this, cmd] {
        if (proc.recOn.load()) { cmd(Engine::B_REST); return; }
        proc.setValue(P_ARP, proc.value(P_ARP) ? 0 : 1);
        touch(P_ARP);
    }, [this] { return proc.value(P_ARP) && !proc.recOn.load() ? 1.0f : 0.0f; })->tipped("ARP");
    arp->q = proc.param(P_ARP);
    arp->label = [this] { return juce::String(proc.recOn.load() ? "REST" : "ARP"); };
    key("TAP", 1285, 478)->does([this, cmd] { if (shift) { cmd(Engine::B_RESTART); shift = false; say("FROM THE TOP"); } else tap(); },
                                [this] { return proc.beat.load() < 0.16f ? 1.0f : 0.0f; })->tipped("CLOCK TAP");
    add<Strip>(*this, true)->setBounds(88, 384, 100, 372);
    add<Pads>(*this)->setBounds(Rect(303, 550, 826, 230).toNearestInt());
}

void Panel::buildSound()
{
    building = V_SOUND;
    juce::uint32 seed = 0xA5E1;
    auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return seed >> 3; };
    for (auto &k : SOUND_KNOBS) add<Knob>(*this, proc.param(k.p), k.p, k.d, true, next())->setBounds(Knob::boundsAt(k.x, RY[k.row] + k.y, k.d).toNearestInt());
    auto *vcm = add<Knob>(*this, proc.apvts.getParameter("vcm"), -1, 44.0f, true, next());
    vcm->setBounds(Knob::boundsAt(1241, RY[3] + KY, 44).toNearestInt());
    vcm->label = "VCM";
    auto key = [&](const char *t, int p, float x, int row, float w = 58, float y = LY2 + 14, float h = 29) {
        auto *k = add<Key>(*this, t, next());
        k->setBounds(Key::boundsAt(x, RY[row] + y, w, h).toNearestInt());
        if (p >= 0) k->of(p);
        return k;
    };
    auto choice = [&](int p, float x, int row, float w, float y = LY2 + 14) { add<Choice>(*this, p)->setBounds(Choice::boundsAt(x, RY[row] + y, w).toNearestInt()); };
    auto curve = [&](Curve::Of o, float x0, float x1, int row, float y0 = LY2 - 8, float y1 = LY2 + 36) { add<Curve>(*this, o)->setBounds(Rect(x0, RY[row] + y0, x1 - x0, y1 - y0).toNearestInt()); };
    key("SYNC", P_SYNC, 296, 0);
    curve(Curve::WAVE1, 64, 246, 0);
    key("KEY", P_O2KEY, 616, 0);
    key("LOW", P_O2LOW, 692, 0);
    curve(Curve::WAVE2, 382, 570, 0);
    choice(P_GLMODE, 1226, 0, 108);
    key("ON", P_GLON, 1316, 0, 48);
    for (int i = 0; i < 2; i++) {
        choice(i ? P_HPKEY : P_LPKEY, i ? 326.0f : 100.0f, 1, 78);
        key("VEL", i ? P_HPVEL : P_LPVEL, i ? 426.0f : 200.0f, 1, 54);
    }
    curve(Curve::FILTER, 516, 926, 1);
    curve(Curve::AMP, 980, 1254, 1);
    key("VEL", P_AVEL, 1309, 1, 54);
    /* LFO, MODULATION, SLIDER, AFTERTOUCH */
    choice(P_LSHAPE, 288, 2, 112, KY);
    key("SYNC", P_LSYNC, 384, 2, 50, KY);
    const char *ln[6] = {"OSC 1", "OSC 2", "PW", "LPF", "HPF", "VCA"};
    for (int i = 0; i < 6; i++) key(ln[i], P_L_O1 + i, 79.0f + 62.0f * (float)i, 2, 46);
    const char *mn[5] = {"FREQ", "SHAPE", "PW", "LPF", "HPF"};
    for (int i = 0; i < 5; i++) key(mn[i], P_M_O1 + i, 473.0f + 58.0f * (float)i, 2, 44);
    add<Strip>(*this, false)->setBounds(Rect(772, RY[2] + LY2 + 1, 288, 26).toNearestInt());
    key("LATCH", P_LATCH, 1108, 2, 56);
    const char *an[6] = {"OSC 1", "OSC 2", "LPF", "HPF", "VCA", "LFO"};
    for (int i = 0; i < 6; i++) key(an[i], P_AT_O1 + i, 1203.0f + 60.0f * (float)(i % 3), 2, 46, LY2 - 9 + 35.0f * (float)(i / 3), 27);
    /* the effects, the keys, the clock, the end */
    for (int f = 0; f < 2; f++)
        for (int k = 0; k < 2; k++)
            add<Name>([this, f, k] { juce::String s(fxParamName(f, proc.value(f ? P_FX2 : P_FX1), k)); return s.isEmpty() ? juce::String("-") : s; })
                ->setBounds(Rect(84, 20).withCentre({(f ? 448.0f : 174.0f) + 82.0f * (float)k, RY[3] + NYL + 6}).toNearestInt());
    choice(P_FX1, 128, 3, 132);
    key("SYNC", P_FX1SYNC, 256, 3, 54);
    choice(P_FX2, 402, 3, 132);
    key("FX ON", P_FXON, 530, 3, 54);
    choice(P_KEYMODE, 676, 3, 136, 44);
    choice(P_SCALE, 676, 3, 136, 93);
    choice(P_BENDRANGE, 676, 3, 136, 142);
    choice(P_ARPMODE, 992, 3, 88, 44);
    choice(P_ARPOCT, 1073, 3, 62, 44);
    choice(P_DIV, 1026, 3, 156, 93);
    choice(P_SEQSTART, 1026, 3, 156);
    key("INT", P_INTCLOCK, 900, 3, 54);
    key("ARP", P_ARP, 822, 3, 54);
    auto *fin = key("FINISH", -1, 1241, 3, 76);
    fin->q = proc.apvts.getParameter("finish");
}

void Panel::buildSeq()
{
    building = V_SEQ;
    juce::uint32 seed = 0xC4A7;
    auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return seed >> 3; };
    add<Steps>(*this)->setBounds(Rect(SX - 14, SY, Steps::WW + 2, Steps::HH).toNearestInt());
    auto key = [&](const char *t, float x, float y, float w, float h, Key::Icon i = Key::NONE) {
        auto *k = add<Key>(*this, t, next(), i);
        k->setBounds(Key::boundsAt(x, y, w, h).toNearestInt());
        return k;
    };
    auto cmd = [this](int b) { proc.command(Proc::C_BUTTON, b); };
    static const char *pg[4] = {"1-16", "17-32", "33-48", "49-64"};
    const float y = LOWY + 14;
    for (int i = 0; i < 4; i++) key(pg[i], 1106.0f + 62.0f * (float)i, y - 34, 52, 27)->does([this, i] { page = i; follow = false; }, [this, i] { return page == i ? 1.0f : 0.0f; })->tipped("PAGE");
    key("FOLLOW", 1137, y + 8, 114, 27)->does([this] { follow = !follow; }, [this] { return follow ? 1.0f : 0.0f; });
    key("CLEAR", 1261, y + 8, 114, 27)->does([this, cmd] {
        if (nowMs() - clearAt < 2500.0) { cmd(Engine::B_CLEAR); say("SEQUENCE CLEARED"); clearAt = -1e9; }
        else { clearAt = nowMs(); say("CLEAR AGAIN TO ERASE"); }
    }, [this] { return nowMs() - clearAt < 2500.0 ? 1.0f : 0.0f; });
    static const char *ln[5] = {"VELOCITY", "CUTOFF", "RES", "DECAY", "SLIDER"};
    for (int i = 0; i < 5; i++) key(ln[i], 118.0f + 86.0f * (float)i, y - 34, 78, 27)->does([this, i] { lane = i; }, [this, i] { return lane == i ? 1.0f : 0.0f; })->tipped(i ? "LOCK LANE" : "VELOCITY LANE");
    key("REC", 105, y + 8, 52, 34, Key::REC)->does([cmd] { cmd(Engine::B_REC); }, [this] { return proc.recOn.load() ? 1.0f : 0.0f; })->tipped("SEQUENCER RECORD");
    key("PLAY", 167, y + 8, 52, 34, Key::PLAY)->does([cmd] { cmd(Engine::B_PLAY); }, [this] { return proc.seqOn.load() ? 1.0f : proc.seqWait.load() ? 0.3f : 0.0f; })->tipped("SEQUENCER PLAY");
    key("TIE", 229, y + 8, 52, 34)->does([cmd] { cmd(Engine::B_TIE); });
    key("REST", 291, y + 8, 52, 34)->does([cmd] { cmd(Engine::B_REST); });
    key("LOCK SEQ", 370, y + 8, 84, 34)->does([this] { proc.seqLock = !proc.seqLock.load(); }, [this] { return proc.seqLock.load() ? 1.0f : 0.0f; });
    key("MARK", 534, y - 34, 48, 27)->does([this] { mark(selCount() == 0); const int n = selCount(); say(n ? juce::String(n) + " NOTES MARKED" : juce::String("NOTHING MARKED")); }, [this] { return selCount() > 0 ? 1.0f : 0.0f; })->tipped("MARK ALL");
    key("LEGATO", 456, y + 8, 68, 34)->does([this] { legato(); });
    key("GLIDE", 529, y + 8, 58, 34)->of(P_GLON);
    struct { int p; float x; } kn[3] = {{P_SEQLEN, 604}, {P_GATELEN, 677}, {P_TEMPO, 750}};
    for (auto &k : kn) add<Knob>(*this, proc.param(k.p), k.p, 40.0f, true, next())->setBounds(Knob::boundsAt(k.x, y - 25, 40).toNearestInt());
    add<Choice>(*this, P_DIV)->setBounds(Choice::boundsAt(870, y - 34, 128).toNearestInt());
    add<Choice>(*this, P_SEQSTART)->setBounds(Choice::boundsAt(870, y + 8, 128).toNearestInt());
    key("INT", 990, y - 34, 58, 27)->of(P_INTCLOCK);
    key("ARP", 990, y + 8, 58, 27)->of(P_ARP);
}

/* ---------------------------------------------------------------------------- the picture --- */
void Panel::paintBackground(juce::Graphics &g, int v)
{
    using namespace juce;
    g.fillAll(Colour(0xff070708));
    /* the rear edge: a dark strip the views' keys sit on */
    auto rear = Rect(0, 0, (float)W, TOP);
    g.setGradientFill(ColourGradient(Colour(0xff0a0b0c), 0, 0, Colour(0xff141618), 0, TOP, false));
    g.fillRect(rear);
    /* the body: fine black lacquer, one lamp up to the left */
    const float lip = v == V_PANEL ? 38.0f : 12.0f, cheek = 26.0f;
    auto body = Rect(cheek, TOP, (float)W - 2 * cheek, (float)H - TOP - lip);
    static_assert(W == 1400);
    const float px = g.getInternalContext().getPhysicalPixelScaleFactor(), sc = jlimit(1.0f, 2.0f, px);
    g.drawImage(parts::coat((int)body.getWidth(), (int)body.getHeight(), sc, Colour(0xff17181a), 150.0f, 40.0f, 620.0f, 0x6B1Fu), body, RectanglePlacement::stretchToFit);
    g.setColour(Colours::white.withAlpha(0.16f));
    g.fillRect(body.withHeight(1.2f));
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.05f), 0, body.getY(), Colours::transparentWhite, 0, body.getY() + 12, false));
    g.fillRect(body.withHeight(12));
    /* the front: it falls away from the lamp */
    auto front = Rect(cheek, body.getBottom(), body.getWidth(), lip);
    g.setGradientFill(ColourGradient(Colour(0xff1d1f21), 0, front.getY(), Colour(0xff0b0c0d), 0, front.getBottom(), false));
    g.fillRect(front);
    g.setColour(Colours::white.withAlpha(0.18f));
    g.fillRect(front.withHeight(1.2f));
    /* the cheeks: moulded plastic, a bevel catching the light */
    for (int s = 0; s < 2; s++) {
        auto c = Rect(s ? (float)W - cheek : 0.0f, TOP - 4.0f, cheek, (float)H - TOP + 4.0f);
        g.setGradientFill(s ? ColourGradient(Colour(0xff101113), c.getX(), 0, Colour(0xff1b1d1f), c.getRight(), 0, false) : ColourGradient(Colour(0xff36393c), c.getX(), 0, Colour(0xff1d1f21), c.getRight(), 0, false));
        g.fillRect(c);
        g.setGradientFill(ColourGradient(Colours::transparentBlack, 0, c.getY(), Colours::black.withAlpha(0.45f), 0, c.getBottom(), false));
        g.fillRect(c);
        g.setColour(Colours::black.withAlpha(0.8f));
        g.fillRect(Rect(s ? c.getX() : c.getRight() - 1.6f, c.getY(), 1.6f, c.getHeight()));
        g.setColour(Colours::white.withAlpha(s ? 0.09f : 0.06f));
        g.fillRect(Rect(s ? c.getX() + 1.6f : c.getRight(), c.getY(), 1.0f, c.getHeight()));
        g.setColour(Colours::white.withAlpha(0.16f));
        g.fillRect(c.withHeight(1.0f));
        g.setColour(Colours::white.withAlpha(0.10f));
        g.fillRect(Rect(c.getX(), body.getBottom(), c.getWidth(), 1.0f));
    }
    std::vector<Rect> printed;
    printedAt = &printed;
    if (v == V_PANEL) paintPanel(g);
    else if (v == V_SOUND) paintSound(g);
    else paintSeq(g);
    printedAt = nullptr;

    /* used, not broken: dust between the parts, two scratches, a palm's trace - never on a part or a print */
    std::vector<Rect> keep;
    for (auto &c : groups) if (c.second < 0 || c.second == v) keep.push_back(c.first->getBounds().toFloat());
    if (v == V_PANEL) for (auto r : {Rect(78, 268, 120, 512), Rect(226, 530, 980, 266), Rect(1215, 722, 140, 60)}) keep.push_back(r);   /* (the wells, the sticker) */
    auto clear = [&keep](Rect r) { for (auto &k : keep) if (k.intersects(r)) return false; return true; };
    Random rn(0x2d17 + v);
    Point<float> hairAt;
    /* (the lacquer alone there, no print and no line: nothing in the picture so far stands out) */
    const auto bare = [&](Rect r) { for (auto &t : printed) if (t.intersects(r)) return false; return true; };
    for (int i = 0; i < 520; i++) {
        const Point<float> q(body.getX() + rn.nextFloat() * body.getWidth(), body.getY() + rn.nextFloat() * body.getHeight());
        const float s = 0.5f + rn.nextFloat() * (rn.nextFloat() < 0.08f ? 1.6f : 0.8f), a = 0.05f + 0.10f * rn.nextFloat();
        if (!clear(Rect(4, 4).withCentre(q))) continue;
        g.setColour(Colour(0xffc4c6c6).withAlpha(a));
        g.fillEllipse(q.x, q.y, s, s);
    }
    /* some of it one can see: a few grains, no two alike, each with its speck of shadow (the lamp stands to the left) */
    for (int i = 0, n = 0; i < 400 && n < 46; i++) {
        const Point<float> q(body.getX() + 6 + rn.nextFloat() * (body.getWidth() - 12), body.getY() + 6 + rn.nextFloat() * (body.getHeight() - 12));
        const float s = 0.9f + 1.2f * rn.nextFloat() * rn.nextFloat(), a = 0.22f + 0.30f * rn.nextFloat(), turn = rn.nextFloat() * 6.28f, thin = 0.5f + 0.5f * rn.nextFloat();
        if (!clear(Rect(7, 7).withCentre(q)) || !bare(Rect(7, 7).withCentre(q))) continue;
        n++;
        Path p;
        for (int c = 0; c < 6; c++) {
            const float t = turn + (float)c * 1.047f, rr = s * (0.55f + 0.45f * rn.nextFloat());
            const Point<float> z(q.x + std::cos(t) * rr, q.y + std::sin(t) * rr * thin);
            if (c == 0) p.startNewSubPath(z); else p.lineTo(z);
        }
        p.closeSubPath();
        g.setColour(Colours::black.withAlpha(0.45f));
        g.fillPath(p, AffineTransform::translation(0.7f, 0.6f));
        g.setColour(Colour(0xffcfd0cc).withAlpha(a));
        g.fillPath(p);
    }
    /* and two hairs of dust, curled, lying where nothing is */
    for (int i = 0, n = 0; i < 4000 && n < 2; i++) {
        const Point<float> q(body.getX() + 30 + rn.nextFloat() * (body.getWidth() - 60), body.getY() + 20 + rn.nextFloat() * (body.getHeight() - 40));
        const float len = n ? 13.0f : 21.0f, t = rn.nextFloat() * 6.28f, bow = (rn.nextFloat() < 0.5f ? -1.0f : 1.0f) * len * 0.55f;
        const Point<float> d(std::cos(t), std::sin(t)), o(-d.y, d.x), e = q + d * len;
        const bool far = n == 0 || q.getDistanceFrom(hairAt) > 420.0f;
        if (!far || !clear(Rect(q, e).expanded(16.0f)) || !bare(Rect(q, e).expanded(13.0f))) continue;
        n++;
        hairAt = q;
        Path p;
        p.startNewSubPath(q);
        p.cubicTo(q + d * (len * 0.3f) + o * bow, q + d * (len * 0.75f) - o * (bow * 0.6f), e);
        g.setColour(Colours::black.withAlpha(0.5f));
        g.strokePath(p, PathStrokeType(0.8f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(0.9f, 1.0f));
        g.setColour(Colour(0xffc9cac6).withAlpha(0.42f));
        g.strokePath(p, PathStrokeType(0.7f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    for (int i = 0, n = 0; i < 300 && n < 7; i++) {
        const Point<float> q(body.getX() + 20 + rn.nextFloat() * (body.getWidth() - 40), body.getY() + 20 + rn.nextFloat() * (body.getHeight() - 40));
        const float len = 8.0f + rn.nextFloat() * 22.0f, a = -0.5f + rn.nextFloat() * 1.0f;
        const Point<float> e(q.x + std::cos(a) * len, q.y + std::sin(a) * len);
        if (!clear(Rect(q, e).expanded(6.0f)) || !bare(Rect(q, e).expanded(4.0f))) continue;
        n++;
        g.setColour(Colours::white.withAlpha(0.05f + 0.05f * rn.nextFloat()));
        g.drawLine(q.x, q.y, e.x, e.y, 0.6f);
    }
}

/* the dots round a knob, the two strokes at its ends */
static void dots(juce::Graphics &g, float x, float y, float r)
{
    g.setColour(PRINT.withAlpha(0.9f));
    for (int i = 0; i < 9; i++) {
        const float a = -SWEEP + 2.0f * SWEEP * (float)i / 8.0f, s = std::sin(a), c = -std::cos(a);
        if (i == 0 || i == 8) g.drawLine(x + s * (r - 4.0f), y + c * (r - 4.0f), x + s * (r + 7.0f), y + c * (r + 7.0f), 2.0f);
        else g.fillEllipse(Rect(4.2f, 4.2f).withCentre({x + s * (r + 1.0f), y + c * (r + 1.0f)}));
    }
}
/* the cutoffs' ring: its strokes thin out towards the way the filter opens */
static void ring(juce::Graphics &g, float x, float y, float r, bool rising)
{
    g.setColour(PRINT.withAlpha(0.88f));
    for (int i = 0; i < 18; i++) {
        const float a = -SWEEP + 2.0f * SWEEP * ((float)i + 0.12f) / 18.0f, b = -SWEEP + 2.0f * SWEEP * ((float)i + 0.86f) / 18.0f, t = (float)i / 17.0f, w = 1.4f + 6.0f * (rising ? t : 1.0f - t);
        juce::Path p;
        p.addCentredArc(x, y, r + w * 0.5f, r + w * 0.5f, 0.0f, a, b, true);
        g.strokePath(p, juce::PathStrokeType(w));
    }
}

void Panel::paintPanel(juce::Graphics &g)
{
    using namespace juce;
    /* the name, printed large; what it is, small on the right */
    g.setColour(PRINT);
    g.setFont(font(Face::logo, 40.0f));
    g.drawText("AR5CH", Rect(74, 66, 190, 44), Justification::centredLeft);
    print(g, "MONO", 1285, 140, 20, 130, 1.0f, true);
    print(g, "GROOVE SYNTHESIZER", 1285, 163, 12.5f, 140, 0.85f);
    print(g, "ONE VOICE, 64 STEPS", 1285, 181, 12.5f, 140, 0.85f);
    tag(g, "SAVE", 138, 229);
    /* the slider's plate and its well */
    auto plate = Rect(78, 268, 120, 512);
    g.setColour(Colours::black.withAlpha(0.75f));
    g.drawRoundedRectangle(plate, 7.0f, 2.0f);
    g.setColour(Colours::black.withAlpha(0.22f));
    g.fillRoundedRectangle(plate, 7.0f);
    g.setColour(Colours::white.withAlpha(0.10f));
    g.drawRoundedRectangle(plate.expanded(1.4f), 8.0f, 0.8f);
    parts::well(g, Rect(82, 352, 112, 424), 13.0f, Colour(0xff0e0f10));
    szoom::record(plate.expanded(6), Rect(60, 14).withCentre({138, 345}));
    /* the endless knobs' names, the display's row */
    auto pair = [&](const char *a, const char *b, float cx, float y) {
        auto f = font(Face::title, 15.0f);
        const float wa = textWidth(f, a), wb = textWidth(font(Face::title, 12.0f), b) + 9.0f, x0 = cx - (wa + 5 + wb) * 0.5f;
        print(g, a, x0 + wa * 0.5f, y, 15, wa + 8, 1.0f, true);
        tag(g, b, x0 + wa + 5 + wb * 0.5f, y, 12.0f);
    };
    pair("PROGRAM /", "x10", 305, 229);
    pair("PARAM /", "CATEGORY", 534, 229);
    print(g, "VALUE", 917, 229, 15, 90, 1.0f, true);
    dots(g, 1145, 166, 43);
    print(g, "VOLUME", 1145, 229, 15, 100, 1.0f, true);
    /* the filters, the envelopes, the LFO, the effects */
    frame(g, {226, 262, 311, 142}, "LPF");
    frame(g, {550, 262, 122, 142}, "HPF");
    frame(g, {767.5f, 262, 301, 142}, "ENVELOPES");
    frame(g, {1081.5f, 262, 127, 142}, "LFO");
    frame(g, {1221.5f, 262, 127, 142}, "FX");
    ring(g, 305, 325, 40, false);
    ring(g, 611, 325, 40, true);
    for (float x : {458.0f, 842.0f, 994.0f}) dots(g, x, 325, 43);
    dots(g, 1145, 325, 43);
    for (auto &k : PANEL_KNOBS) if (k.y > 300 && k.name[0]) print(g, k.name, k.x, 386, 15, 116, 1.0f, true);
    pair("FREQ /", "AMT", 1145, 386);
    print(g, "ON", 1285, 362, 15, 60, 1.0f, true);
    /* the row of keys */
    print(g, "OCTAVE", 370, 436, 15, 110, 1.0f, true);
    print(g, "SEQUENCER", 663, 436, 15, 130, 1.0f, true);
    print(g, "KEYBOARD", 930, 436, 15, 120, 1.0f, true);
    print(g, "CLOCK", 1232, 436, 15, 80, 1.0f, true);
    tag(g, "SEMITONE -", 307, 511);
    tag(g, "SEMITONE +", 433, 511);
    tag(g, "LOCK SEQ", 726, 511);
    tag(g, "SLEW", 868, 511);
    tag(g, "RESTART", 1285, 511);
    print(g, "BPM", 1209, 487, 14, 40, 1.0f, true);
    tag(g, "DIVIDE", 1212, 506);
    /* the pads' field: a glass-smooth floor in a wide well */
    parts::well(g, Rect(226, 530, 980, 266), 18.0f, Colour(0xff0d0e0f));
    auto fl = Rect(246, 550, 940, 226);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.045f), fl.getX(), fl.getY(), Colours::transparentWhite, fl.getX() + 460, fl.getBottom(), false));
    g.fillRect(fl);
    szoom::record(Rect(222, 526, 988, 274), Rect(200, 14).withCentre({716, 538}));
    /* the maker's sticker, a hair askew, its corners rubbed */
    {
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(-0.02f, 1284, 752));
        auto st = Rect(122, 40).withCentre({1284, 752});
        g.setColour(Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(st.translated(1.2f, 1.8f), 3.0f);
        g.setGradientFill(ColourGradient(Colour(0xff202326), st.getX(), st.getY(), Colour(0xff121416), st.getX(), st.getBottom(), false));
        g.fillRoundedRectangle(st, 3.0f);
        g.setColour(Colours::white.withAlpha(0.22f));
        g.drawRoundedRectangle(st.reduced(0.4f), 3.0f, 0.7f);
        drawTag(g, st.reduced(9, 8), Colour(0xffd9d6cc).withAlpha(0.88f), RectanglePlacement::centred);
        Random r(9);
        for (int i = 0; i < 46; i++) {
            g.setColour(Colour(0xff17191b).withAlpha(0.5f + 0.4f * r.nextFloat()));
            const float s = 0.5f + 1.3f * r.nextFloat();
            g.fillEllipse(st.getX() + 9 + r.nextFloat() * 104, st.getY() + 22 + 9 * r.nextFloat(), s, s);
        }
        Path c;
        c.addTriangle(st.getRight() - 9, st.getY(), st.getRight(), st.getY(), st.getRight(), st.getY() + 8);
        g.setColour(Colours::white.withAlpha(0.13f));
        g.fillPath(c);
    }
}

void Panel::paintSound(juce::Graphics &g)
{
    for (auto &s : SOUND) frame(g, {s.x0, RY[s.row], s.x1 - s.x0, RH_}, s.name);
    for (auto &k : SOUND_KNOBS) {
        const float x = k.x, y = RY[k.row] + k.y, r = k.d * 0.5f + 5.0f;
        g.setColour(PRINT.withAlpha(0.65f));                               /* (the ends and the middle of its travel) */
        for (float a : {-SWEEP, 0.0f, SWEEP}) g.drawLine(x + std::sin(a) * r, y - std::cos(a) * r, x + std::sin(a) * (r + 5.0f), y - std::cos(a) * (r + 5.0f), 1.5f);
        if (k.name[0]) print(g, k.name, x, y + k.d * 0.5f + (k.d < 40 && k.y < KY ? 14.0f : 17.0f), 14, k.d > 40 ? 78.0f : 56.0f, 1.0f, true);
    }
    print(g, "VCM", 1241, RY[3] + KY + 39, 14, 70, 1.0f, true);
    for (float a : {-SWEEP, 0.0f, SWEEP}) { g.setColour(PRINT.withAlpha(0.65f)); g.drawLine(1241 + std::sin(a) * 27, RY[3] + KY - std::cos(a) * 27, 1241 + std::sin(a) * 32, RY[3] + KY - std::cos(a) * 32, 1.5f); }
    auto small = [&](const char *t, float x, int row, float y) { print(g, t, x, RY[row] + y, 12.5f, 150, 0.8f); };
    small("KEY FOLLOW", 100, 1, 116);
    small("KEY FOLLOW", 326, 1, 116);
    small("SHAPE", 288, 2, 26);
    small("DESTINATION", 234, 2, 116);
    small("OSC 1 AND FILTER DESTINATION", 589, 2, 116);
    small("TOUCH", 916, 2, 116);
    small("TYPE", 128, 3, 116);
    small("TYPE", 402, 3, 116);
    small("PRIORITY", 676, 3, 23);
    small("PAD SCALE", 676, 3, 72);
    small("PITCH BEND", 676, 3, 121);
    small("ARP ORDER", 992, 3, 23);
    small("OCT", 1073, 3, 23);
    small("DIVIDE", 1026, 3, 72);
    small("SEQ START", 1026, 3, 121);
}

void Panel::paintSeq(juce::Graphics &g)
{
    frame(g, {44, 78, 1312, 672}, "SEQUENCE");
    print(g, "LENGTH", 604, LOWY + 24, 14, 76, 1.0f, true);
    print(g, "GATE", 677, LOWY + 24, 14, 70, 1.0f, true);
    print(g, "BPM", 750, LOWY + 24, 14, 70, 1.0f, true);
    print(g, "DIVIDE", 870, LOWY - 43, 12.5f, 90, 0.8f);
    print(g, "SEQ START", 870, LOWY + 47, 12.5f, 90, 0.8f);
}

void Panel::paint(juce::Graphics &g)
{
    const float sc = g.getInternalContext().getPhysicalPixelScaleFactor(), full = sharp.full(sc);
    const int v = view;
    if (!keptTried[v]) {                                                  /* (a window opened again: the picture the last one drew) */
        keptTried[v] = true;
        if (keptFace->img[v].isValid() && std::abs(keptFace->scale[v] - full) < 0.01f) { background[v] = keptFace->img[v]; backgroundScale[v] = full; }
    }
    if (sharp.remake(background[v], backgroundScale[v], full)) {
        backgroundScale[v] = full;
        background[v] = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background[v]);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, v);
        keptFace->img[v] = background[v];
        keptFace->scale[v] = full;
    }
    g.drawImage(background[v], getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale[v], [this, v](juce::Graphics &zg, float) { paintBackground(zg, v); });
}

void Panel::timerCallback()
{
    for (auto &l : live) if (l.second < 0 || l.second == view) l.first->poll();
    if (const int i = watch.poll(proc); i >= 0 && isShowing()) {          /* (a controller or the host moved one: into the display) */
        auto *moved = proc.getParameters()[i];
        for (int p = 0; p < NPARAM; p++) if (proc.param(p) == moved) { touch(p); break; }
    }
}

std::vector<szoom::Section> Panel::zoomSections()
{
    return szoom::collect([this](juce::Graphics &g) { paintBackground(g, view); });
}

/* ============================================================================== the editor === */
Ar5chEditor::Ar5chEditor(Ar5chProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    setOpaque(true);
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, Ar5chPanel::W, Ar5chPanel::H);
    const double W = Ar5chPanel::W, H = Ar5chPanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) area = d->userArea;
    const double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    /* the first time: at most 100 % and about 70 % of the screen; after that as it was left, never larger than the screen */
    const double first = juce::jmin(1.0, 0.70 * area.getWidth() / W, 0.70 * area.getHeight() / H);
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    const double s = juce::jlimit(0.4, fit, proc.uiScaleSet.load() ? (double)proc.uiScale.load() : winsize::last("AR5CH", first));
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, "AR5CH");
    help.withZoom();
    help.onChange = [this] { setZoom(); };
    panel.onView = [this] { setZoom(); };
    setZoom();
    addAndMakeVisible(help);
    placeHelp();
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Key *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Choice *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Strip *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Pads *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Oled *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<TopKey *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Steps *>(&c)) return k->tip();
        return {};
    });
    if (welcome::pending("AR5CH")) {
        welcome::Card::Info wi;
        wi.plugin = "AR5CH";
        wi.title = "AR5CH";
        wi.glow = ICE;
        for (int i = 1; i < NFACTORY && i <= 3; i++) {
            juce::String n(FACTORY[i].name);
            wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n);
        }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<Ar5chEditor>(this)] { if (sp != nullptr) sp->welcomeCard.reset(); };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}
Ar5chEditor::~Ar5chEditor()
{
    if (sized && getWidth() > 0) {
        proc.uiScale = scaleNow();
        proc.uiScaleSet = true;
        winsize::remember("AR5CH", (double)scaleNow());
    }
}
void Ar5chEditor::setZoom() { zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>()); }
void Ar5chEditor::paint(juce::Graphics &g) { g.fillAll(juce::Colour(0xff070708)); }
void Ar5chEditor::placeHelp() { help.place(1305.0f / Ar5chPanel::W, 25.0f / Ar5chPanel::H, 30.0f / Ar5chPanel::W); }
void Ar5chEditor::resized()
{
    if (welcomeCard != nullptr) welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    zoom.resized();
    if (!sized) return;
    proc.uiScale = scaleNow();
    proc.uiScaleSet = true;
    winsize::remember("AR5CH", (double)scaleNow());
}
