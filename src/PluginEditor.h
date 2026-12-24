/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
/* The editor. PANEL: the box as it stands on a table - the slider in its well on the left, the knobs with their spun
 * metal caps, the lit keys, the thirteen pads. SOUND: every parameter of the voice, section by section. SEQ: the 64
 * steps as a roll, sixteen at a time, with velocity and the locks under it. 1400 x 880, scaled to the window. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/Render.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
#include "../common/SwtdPicture.h"

namespace swtdkeep { struct Face { juce::Image img[3]; float scale[3] = {}; }; }   /* the views' pictures, shared by the windows of this plugin */

class Ar5chPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1400, H = 880;
    enum View { V_PANEL, V_SOUND, V_SEQ, NVIEW };
    explicit Ar5chPanel(Ar5chProcessor &);
    ~Ar5chPanel() override;
    void paint(juce::Graphics &) override;
    Ar5chProcessor &proc;
    szoom::Sharp sharp;
    std::vector<szoom::Section> zoomSections();
    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };

    int view = V_PANEL;
    void setView(int v);
    std::function<void()> onView;

    int cur = ar5::P_CUT;                       /* the parameter in the display (the last one touched) */
    double curAt = -1e9;
    juce::String message;
    double messageAt = -1e9;
    void touch(int p);
    void say(const juce::String &m);
    bool saying() const;
    void programMenu(juce::Rectangle<int> screen);
    void writeDialog();
    void stepProgram(int d);
    void stepParam(int d, bool category);
    void stepValue(int d);
    void turnClock(int d);
    void tap();
    void redrawPanel();

    bool shift = false;                         /* SHIFT (a click latches it) */
    int octave = 0, semitone = 0;               /* the pads' */
    int page = 0, lane = 0, rollLow = 42;       /* SEQ: the page, the lane under the roll (0 velocity, then the locks), the roll's lowest note */
    bool follow = true;
    bool sel[ar5::NSTEP] = {};                  /* the notes marked in the roll */
    int selCount() const;
    void mark(bool on);                         /* all of them, or none */
    void legato();                              /* the marked notes (none marked: all) each into the next, or back to GATE LENGTH */
    double noteLen(int s) const;                /* a note's length in steps, its ties with it */
    int noteRoom(int s) const;                  /* how many steps to the next note */
    void setNoteLen(int s, double steps);       /* (past the next note's start: drawn into it) */
    double clearAt = -1e9;

private:
    void timerCallback() override;
    void buildTop();
    void buildPanel();
    void buildSound();
    void buildSeq();
    void paintBackground(juce::Graphics &, int v);
    void paintPanel(juce::Graphics &);
    void paintSound(juce::Graphics &);
    void paintSeq(juce::Graphics &);
    rvui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<std::pair<juce::Component *, int>> groups;      /* (each part and its view, -1: always there) */
    std::vector<std::pair<Live *, int>> live;
    int building = -1;
    juce::Image background[NVIEW];
    float backgroundScale[NVIEW] = {};
    bool keptTried[NVIEW] = {};
    juce::SharedResourcePointer<swtdkeep::Face> keptFace;
    swtd::ParamWatch watch;
    std::vector<double> taps;
    juce::Component::SafePointer<juce::AlertWindow> dialog;

public:
    template <class T, class... A> T *add(A &&...a);
};

class Ar5chEditor : public juce::AudioProcessorEditor
{
public:
    explicit Ar5chEditor(Ar5chProcessor &);
    ~Ar5chEditor() override;
    void resized() override;
    void paint(juce::Graphics &) override;
    bool sized = false;
    Ar5chPanel &getPanel() { return panel; }

private:
    void placeHelp();
    void setZoom();
    Ar5chProcessor &proc;
    juce::SharedResourcePointer<rvui::UiResources> resources;
    Ar5chPanel panel;
    szoom::Driver zoom{*this, panel, (float)Ar5chPanel::W, (float)Ar5chPanel::H, rvui::col::legend, rvui::col::legend, &panel.sharp};
    swtd::Tips tips{this, "ar5ch", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"ar5ch"};
    std::unique_ptr<welcome::Card> welcomeCard;
    float scaleNow() const { return (float)getWidth() / (float)Ar5chPanel::W; }
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Ar5chEditor)
};
