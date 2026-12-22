/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
/* AR5CH as a plugin (VST3, AU on the Mac, LV2, CLAP) and a standalone app: the engine (dsp/Engine.h), its parameters for
 * the host (automation, saved with the project), the factory programs and the player's own, MIDI in (notes, velocity,
 * aftertouch, pitch bend, mod wheel, CC 74, sustain), the host's tempo and position. The panel's buttons and the
 * sequence's edits reach the engine through a small queue. */
#pragma once
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "Engine.h"
#include "SwtdMidiLearn.h"
#include "Presets.h"
#include "SwtdRemote.h"

class Ar5chProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    Ar5chProcessor();
    ~Ar5chProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "AR5CH"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    static constexpr int HOST_PROGRAMS = 1024;
    int getNumPrograms() override { return wrapperType == wrapperType_VST3 ? juce::jmax(HOST_PROGRAMS, programCount()) : programCount(); }
    int programCount() const { return ar5::NFACTORY + (int)userPrograms.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter *param(int p) const { return params[p]; }
    int value(int p) const;
    void setValue(int p, int v);

    enum Cmd { C_PANIC, C_BUTTON, C_STEP, C_STEPVEL, C_SLEW, C_LEN, C_LOCK };
    /* the sequence as the panel and the saved program see it (the engine's copy is the one that plays) */
    std::atomic<int> stepMirror[ar5::NSTEP] = {}, velMirror[ar5::NSTEP] = {}, slewMirror[ar5::NSTEP] = {}, lenMirror[ar5::NSTEP] = {}, lockMirror[ar5::NLOCK][ar5::NSTEP] = {};
    void setStep(int i, int v) { if (i >= 0 && i < ar5::NSTEP) { stepMirror[i].store(v); command(C_STEP, i * 256 + v + 128); } }
    void setStepVel(int i, int v) { if (i >= 0 && i < ar5::NSTEP) { v = juce::jlimit(1, 127, v); velMirror[i].store(v); command(C_STEPVEL, i * 256 + v); } }
    void setStepSlew(int i, int v) { if (i >= 0 && i < ar5::NSTEP) { slewMirror[i].store(v ? 1 : 0); command(C_SLEW, i * 256 + (v ? 1 : 0)); } }
    void setStepLen(int i, int v) { if (i >= 0 && i < ar5::NSTEP) { v = v <= 0 ? 0 : v > 100 ? ar5::LEN_OVER : juce::jmax(5, v); lenMirror[i].store(v); command(C_LEN, i * 256 + v); } }
    void setStepLock(int k, int i, int v) { if (i >= 0 && i < ar5::NSTEP && k >= 0 && k < ar5::NLOCK) { v = juce::jlimit(-1, 1000, v); lockMirror[k][i].store(v); command(C_LOCK, (k * 64 + i) * 2048 + v + 1); } }
    std::atomic<bool> recOn{false}, seqLock{false};   /* (seqLock, LOCK SEQ: another program keeps this sequence) */
    std::atomic<int> stepNow{-1};
    void command(Cmd c, int v = 0);

    /* what the engine shows (the panel's lights) */
    std::atomic<float> envLed{0.0f}, lfoLed{0.0f}, beat{0.0f}, meter{0.0f};
    std::atomic<bool> gateLed{false}, seqOn{false}, seqWait{false}, hostRuns{false};
    std::atomic<int> noteNow{-1};
    std::atomic<float> bpmNow{120.0f};
    juce::MidiKeyboardState keyboardState;
    juce::MidiMessageCollector uiMidi;
    std::atomic<float> uiScale{0.9f};
    std::atomic<int> uiView{0};
    std::atomic<bool> uiScaleSet{false};

    juce::String programName() const;
    void setProgramName(const juce::String &);

    std::vector<ar5::Program> userPrograms;
    std::vector<juce::String> userCategories;
    std::vector<juce::File> userFiles;
    static juce::File programFolder();
    void loadUserPrograms();
    void rescanUser()
    {
        auto cur = getProgramName(program);
        loadUserPrograms();
        if (getProgramName(program) != cur)
            for (int i = programCount(); --i >= 0;)
                if (getProgramName(i) == cur) {
                    program = i;
                    break;
                }
        updateHostDisplay(ChangeDetails().withProgramChanged(true));
    }
    int writeProgram(const juce::String &name);
    ar5::Program currentProgram() const;
    bool compare = false;
    void setCompare(bool on);
    bool edited() const;
    void loadSound(const ar5::Program &p);

private:
    ar5::Engine engine;
    juce::RangedAudioParameter *params[ar5::NPARAM] = {};
    int16_t sent[ar5::NPARAM] = {};
    int program = 0;
    

    mutable juce::SpinLock progLock;
    ar5::Program pending, live;
    std::atomic<bool> pendingSet{false};
    ar5::Program editKept;

    struct Command {
        int c, v;
    };
    juce::AbstractFifo fifo{1024};
    std::array<Command, 1024> cmds;

    void handleMidi(const juce::MidiMessage &m);
    void applyProgram(const ar5::Program &p, bool toHost);
    void mirrorSteps(const ar5::Program &p);
    void stepsOf(ar5::Program &p) const;
    const ar5::Program &storedProgram() const;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static void programToXml(const ar5::Program &p, juce::XmlElement &x);
    static bool programFromXml(const juce::XmlElement &x, ar5::Program &p);

public:
    swtd::remote::Remote remote{"AR5CH", juce::Colour(0xff7fdcff), this};

private:
    void setupRemote();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Ar5chProcessor)
};
