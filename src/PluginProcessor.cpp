/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "SwtdPresets.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include "PanelDialog.h"
#include "SwtdWelcome.h"
#include "WindowSize.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include "SwtdFolder.h"

using namespace ar5;

/* ------------------------------------------------------------------------------- parameters --- */
juce::AudioProcessorValueTreeState::ParameterLayout Ar5chProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NPARAM; p++) {
        const ParamDef &d = PARAMS[p];
        layout.add(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID{d.id, 1}, d.name, d.lo, d.hi, d.def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction([p](int v, int) {
                char t[32];
                paramText(p, v, t, sizeof t);
                return juce::String(t);
            })));
    }
    /* FINISH: the console at the end (on unless switched off) */
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"finish", 1}, "Finish", true));
    /* VCM: every channel its own small, fixed character (0: all alike) */
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"vcm", 1}, "VCM", juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 50.0f,
                                                           juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return v < 0.5f ? juce::String("OFF") : juce::String((int)v) + " %"; })));
    return layout;
}

Ar5chProcessor::Ar5chProcessor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "AR5CH", createLayout())
{
    for (int p = 0; p < NPARAM; p++)
        params[p] = apvts.getParameter(PARAMS[p].id);
    welcome::firstRun("AR5CH", winsize::file("AR5CH").existsAsFile());
    loadUserPrograms();
    live = FACTORY[0];
    applyProgram(FACTORY[0], true);
    setupRemote();
}

void Ar5chProcessor::loadSound(const Program &p)
{
    compare = false;
    applyProgram(p, true);
    setProgramName(juce::String(p.name));
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

/* the phone remote: the slider, the filters, the envelopes, the effects; PLAY, PANIC, the programs */
void Ar5chProcessor::setupRemote()
{
    remote.addParam("slider", "Slider", "PERFORM");
    remote.addParam("cut", "Cutoff", "FILTER");
    remote.addParam("res", "Resonance", "FILTER");
    remote.addParam("hcut", "HPF Cutoff", "FILTER");
    remote.addParam("lpamt", "Env Amount", "FILTER");
    remote.addParam("eatt", "Attack", "ENV");
    remote.addParam("edec", "Decay/Rel", "ENV");
    remote.addParam("lfreq", "LFO Freq", "LFO");
    remote.addParam("lamt", "LFO Amount", "LFO");
    remote.addParam("fx1mix", "FX 1 Mix", "FX");
    remote.addParam("fx2mix", "FX 2 Mix", "FX");
    remote.addParam("mvol", "Volume", "PERFORM");
    remote.addAction("play", "Play", "PERFORM", [this] { command(C_BUTTON, ar5::Engine::B_PLAY); }, swtd::remote::Kind::pad);
    remote.addAction("panic", "Panic", "PERFORM", [this] { command(C_PANIC); }, swtd::remote::Kind::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = programCount();
                              if (n > 0)
                                  setCurrentProgram((juce::jlimit(0, n - 1, getCurrentProgram()) + d + n) % n);
                          },
                          [this] { return programName(); });
    remote.start();
}

int Ar5chProcessor::value(int p) const { return (int)std::lround(params[p]->convertFrom0to1(params[p]->getValue())); }
void Ar5chProcessor::setValue(int p, int v)
{
    auto *q = params[p];
    v = juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, v);
    swtd::gestureBegin(q);
    q->setValueNotifyingHost(q->convertTo0to1((float)v));
    swtd::gestureEnd(q);
}

void Ar5chProcessor::command(Cmd c, int v)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0)
        cmds[(size_t)s1] = {(int)c, v};
    else if (n2 > 0)
        cmds[(size_t)s2] = {(int)c, v};
    fifo.finishedWrite(n1 + n2);
}

/* ------------------------------------------------------------------------------- programs --- */
void Ar5chProcessor::mirrorSteps(const Program &p)
{
    for (int i = 0; i < NSTEP; i++) {
        stepMirror[i].store(p.step[i]);
        velMirror[i].store(p.vel[i]);
        slewMirror[i].store(p.slew[i]);
        lenMirror[i].store(p.len[i]);
        for (int k = 0; k < NLOCK; k++) lockMirror[k][i].store(p.lock[k][i]);
    }
}
void Ar5chProcessor::stepsOf(Program &p) const
{
    for (int i = 0; i < NSTEP; i++) {
        p.step[i] = (int8_t)stepMirror[i].load();
        p.vel[i] = (int8_t)velMirror[i].load();
        p.slew[i] = (int8_t)slewMirror[i].load();
        p.len[i] = (int8_t)lenMirror[i].load();
        for (int k = 0; k < NLOCK; k++) p.lock[k][i] = (int16_t)lockMirror[k][i].load();
    }
}
void Ar5chProcessor::applyProgram(const Program &p, bool toHost)
{
    mirrorSteps(p);
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = p;
        live = p;
    }
    if (toHost)
        for (int i = 0; i < NPARAM; i++)
            params[i]->setValueNotifyingHost(params[i]->convertTo0to1((float)p.p[i]));
    /* (the parameters first, the flag last: no block takes the new program with the old values) */
    pendingSet.store(true);
}

const Program &Ar5chProcessor::storedProgram() const
{
    return program < NFACTORY ? FACTORY[program] : userPrograms[(size_t)(program - NFACTORY)];
}

void Ar5chProcessor::setCurrentProgram(int index)
{
    if (index < 0 || index >= programCount())
        return;
    Program next = FACTORY[0];
    program = index;
    compare = false;
    next = storedProgram();
    if (seqLock.load()) {                                                 /* LOCK SEQ: the sound changes, the sequence plays on */
        stepsOf(next);
        for (int p : {P_SEQLEN, P_DIV, P_GATELEN, P_SEQSTART, P_TEMPO, P_INTCLOCK}) next.p[p] = (int16_t)value(p);
    }
    applyProgram(next, true);
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String Ar5chProcessor::getProgramName(int index)
{
    if (index >= 0 && index < NFACTORY)
        return juce::String(FACTORY[index].name);
    if (index >= NFACTORY && index < programCount())
        return juce::String(userPrograms[(size_t)(index - NFACTORY)].name);
    return {};
}

juce::String Ar5chProcessor::programName() const
{
    juce::SpinLock::ScopedLockType lock(progLock);
    return juce::String(live.name);
}
void Ar5chProcessor::setProgramName(const juce::String &n)
{
    juce::SpinLock::ScopedLockType lock(progLock);
    std::snprintf(live.name, NAME_LEN, "%s", n.substring(0, NAME_LEN - 1).toRawUTF8());
}

Program Ar5chProcessor::currentProgram() const
{
    Program p;
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        p = live;
    }
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)value(i);
    stepsOf(p);
    return p;
}

bool Ar5chProcessor::edited() const
{
    if (program < 0 || program >= programCount())
        return false;
    const Program &s = storedProgram();
    for (int i = 0; i < NPARAM; i++)
        if (i != P_SLIDER && value(i) != s.p[i])
            return true;
    Program now = s;
    stepsOf(now);
    return std::memcmp(now.step, s.step, sizeof s.step) != 0 || std::memcmp(now.vel, s.vel, sizeof s.vel) != 0
        || std::memcmp(now.slew, s.slew, sizeof s.slew) != 0 || std::memcmp(now.len, s.len, sizeof s.len) != 0 || std::memcmp(now.lock, s.lock, sizeof s.lock) != 0;
}

void Ar5chProcessor::setCompare(bool on)
{
    if (on == compare)
        return;
    if (on) {
        editKept = currentProgram();
        compare = true;
        applyProgram(storedProgram(), true);
    } else {
        compare = false;
        applyProgram(editKept, true);
    }
}

juce::File Ar5chProcessor::programFolder() { return swtd::folder::of("AR5CH").getChildFile("Programs"); }

static const char *const LOCK_ID[NLOCK] = {"lockcut", "lockres", "lockdecay", "lockslider"};
void Ar5chProcessor::programToXml(const Program &p, juce::XmlElement &x)
{
    x.setAttribute("name", juce::String(p.name));
    x.setAttribute("version", 1);
    for (int i = 0; i < NPARAM; i++)
        x.setAttribute(PARAMS[i].id, (int)p.p[i]);
    auto put = [&x](const char *id, auto get) {
        juce::StringArray s;
        for (int i = 0; i < NSTEP; i++) s.add(juce::String((int)get(i)));
        x.setAttribute(id, s.joinIntoString(","));
    };
    put("seq", [&](int i) { return p.step[i]; });
    put("vel", [&](int i) { return p.vel[i]; });
    put("slew", [&](int i) { return p.slew[i]; });
    put("len", [&](int i) { return p.len[i]; });
    for (int k = 0; k < NLOCK; k++) put(LOCK_ID[k], [&](int i) { return p.lock[k][i]; });
}

bool Ar5chProcessor::programFromXml(const juce::XmlElement &x, Program &p)
{
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", x.getStringAttribute("name", "Program").substring(0, NAME_LEN - 1).toRawUTF8());
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)juce::jlimit(PARAMS[i].lo, PARAMS[i].hi, x.getIntAttribute(PARAMS[i].id, PARAMS[i].def));
    auto get = [&x](const char *id, int lo, int hi, auto put) {
        if (!x.hasAttribute(id)) return;
        auto s = juce::StringArray::fromTokens(x.getStringAttribute(id), ",", "");
        for (int i = 0; i < NSTEP && i < s.size(); i++) put(i, juce::jlimit(lo, hi, s[i].getIntValue()));
    };
    get("seq", -2, 127, [&](int i, int v) { p.step[i] = (int8_t)v; });
    get("vel", 1, 127, [&](int i, int v) { p.vel[i] = (int8_t)v; });
    get("slew", 0, 1, [&](int i, int v) { p.slew[i] = (int8_t)v; });
    get("len", 0, LEN_OVER, [&](int i, int v) { p.len[i] = (int8_t)v; });
    for (int k = 0; k < NLOCK; k++) get(LOCK_ID[k], -1, 1000, [&](int i, int v) { p.lock[k][i] = (int16_t)v; });
    return true;
}

void Ar5chProcessor::loadUserPrograms()
{
    userPrograms.clear();
    userFiles.clear();
    userCategories.clear();
    for (auto &e : swtd::presets::scan(programFolder(), "*.ar5ch"))
        if (auto &f = e.file; auto xml = juce::XmlDocument::parse(f))
            if (xml->hasTagName("AR5CHPROGRAM")) {
                Program p;
                if (programFromXml(*xml, p)) {
                    userPrograms.push_back(p);
                    userFiles.push_back(f);
                    userCategories.push_back(e.category);
                }
            }
}

int Ar5chProcessor::writeProgram(const juce::String &name)
{
    auto clean = name.trim().substring(0, NAME_LEN - 1);
    if (clean.isEmpty())
        return -1;
    Program p = currentProgram();
    std::snprintf(p.name, NAME_LEN, "%s", clean.toRawUTF8());
    juce::XmlElement xml("AR5CHPROGRAM");
    programToXml(p, xml);
    auto folder = programFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".ar5ch")))
        return -1;
    setProgramName(clean);
    loadUserPrograms();
    for (size_t i = 0; i < userPrograms.size(); i++)
        if (juce::String(userPrograms[i].name) == clean) {
            program = NFACTORY + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

/* ------------------------------------------------------------------------------- the block --- */
bool Ar5chProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto in = layouts.getMainInputChannelSet();
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (!(in.isDisabled() || in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono()))
        return false;
    for (int b = 1; b < layouts.outputBuses.size(); b++) {
        auto s = layouts.outputBuses[b];
        if (!(s.isDisabled() || s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo()))
            return false;
    }
    return true;
}

void Ar5chProcessor::prepareToPlay(double sampleRate, int)
{
    uiMidi.reset(sampleRate);
    engine.prepare(sampleRate);
    Program cur = currentProgram();
    {
        juce::SpinLock::ScopedLockType lock(progLock);
        pending = cur;
    }
    pendingSet.store(true);
}

void Ar5chProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it) */
    if (midiLearn.handle(m, *this, false))
        return;
    const int ch = m.getChannel();
    if (m.isNoteOn())
        engine.noteOn(ch, m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        engine.noteOff(ch, m.getNoteNumber());
    else if (m.isPitchWheel())
        engine.bend(ch, (float)(m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure())
        engine.pressure(ch, (float)m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())
        engine.pressure(ch, (float)m.getAfterTouchValue() / 127.0f);
    else if (m.isSustainPedalOn() || m.isSustainPedalOff())
        engine.sustain(ch, m.isSustainPedalOn());
    else if (m.isController()) {
        const int cc = m.getControllerNumber();
        const float v = (float)m.getControllerValue() / 127.0f;
        switch (cc) {
        case 1: engine.modWheel(ch, v); break;
        case 74: engine.cutoffCC(ch, v); break;   /* (the cutoff moved round its knob, never held) */
        case 120: engine.panic(); break;
        case 123: engine.allOff(); break;
        case 121:
            engine.bend(ch, 0.0f);
            engine.modWheel(ch, 0.0f);
            engine.pressure(ch, 0.0f);
            engine.cutoffCC(ch, 0.5f);
            engine.sustain(ch, false);
            break;
        default: break;
        }
    } else if (m.isAllNotesOff() || m.isAllSoundOff())
        engine.allOff();
}

void Ar5chProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    auto main = getBusBuffer(buffer, false, 0);
    float *L = main.getWritePointer(0), *R = main.getWritePointer(main.getNumChannels() > 1 ? 1 : 0);

    if (pendingSet.exchange(false)) {
        Program p;
        bool got = false;
        {
            juce::SpinLock::ScopedTryLockType lock(progLock);   /* (never wait for the message thread here) */
            if (lock.isLocked()) {
                p = pending;
                got = true;
            }
        }
        if (!got)
            pendingSet.store(true);                              /* busy: the next block */
        else {
            engine.setProgram(p);
            for (int i = 0; i < NPARAM; i++)
                sent[i] = p.p[i];
        }
    }
    for (int i = 0; i < NPARAM; i++) {
        int v = (int)std::lround(params[i]->convertFrom0to1(params[i]->getValue()));
        if (v != sent[i]) {
            engine.setParam(i, v);
            sent[i] = (int16_t)v;
        }
    }
    engine.setVcm(apvts.getRawParameterValue("vcm")->load() / 100.0f);
    engine.setFinish(apvts.getRawParameterValue("finish")->load() > 0.5f);
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead(fifo.getNumReady(), s1, n1, s2, n2);
        auto run = [&](const Command &c) {
            switch (c.c) {
            case C_BUTTON: engine.button(c.v); break;
            case C_STEP: engine.setStep(c.v >> 8, (c.v & 255) - 128); break;
            case C_STEPVEL: engine.setStepVel(c.v >> 8, c.v & 255); break;
            case C_SLEW: engine.setStepSlew(c.v >> 8, c.v & 255); break;
            case C_LEN: engine.setStepLen(c.v >> 8, c.v & 255); break;
            case C_LOCK: engine.setStepLock((c.v / 2048) >> 6, (c.v / 2048) & 63, c.v % 2048 - 1); break;
            case C_PANIC: engine.panic(); break;
            default: break;
            }
        };
        for (int i = 0; i < n1; i++) run(cmds[(size_t)(s1 + i)]);
        for (int i = 0; i < n2; i++) run(cmds[(size_t)(s2 + i)]);
        fifo.finishedRead(n1 + n2);
    }
    double bpm = (double)sent[P_TEMPO], ppq = 0.0;                     /* (no host's tempo: the panel's) */
    bool playing = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm(); b && wrapperType != wrapperType_Standalone) bpm = *b;
            playing = pos->getIsPlaying() && wrapperType != wrapperType_Standalone;
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    engine.host(playing, ppq, bpm);
    uiMidi.removeNextBlockOfMessages(midi, n);
    int done = 0;
    auto renderTo = [&](int a, int b) {
        engine.render(L + a, R + a, b - a);
    };
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > done) {
            renderTo(done, at);
            done = at;
        }
        handleMidi(meta.getMessage());
    }
    if (n > done)
        renderTo(done, n);
    envLed.store(engine.envLed(), std::memory_order_relaxed);
    lfoLed.store(engine.lfoLed(), std::memory_order_relaxed);
    gateLed.store(engine.gateLed(), std::memory_order_relaxed);
    seqOn.store(engine.seqRunning(), std::memory_order_relaxed);
    seqWait.store(engine.seqWaiting(), std::memory_order_relaxed);
    beat.store(engine.beat(), std::memory_order_relaxed);
    noteNow.store(engine.lineNote(), std::memory_order_relaxed);
    hostRuns.store(playing, std::memory_order_relaxed);
    bpmNow.store(sent[P_INTCLOCK] ? (float)sent[P_TEMPO] : (float)bpm, std::memory_order_relaxed);
    recOn.store(engine.recording(), std::memory_order_relaxed);
    stepNow.store(engine.stepShown(), std::memory_order_relaxed);
    /* what was recorded, into the program that is kept */
    for (int v = 0, i; (i = engine.takeStepChange(v)) != -1;) {
        if (i >= 0 && i < NSTEP) { const int nt = v < 0 || (v & 255) >= 128 ? (int)(int8_t)(v & 255) : v & 255; stepMirror[i].store(nt); lenMirror[i].store(0); velMirror[i].store(juce::jlimit(1, 127, (v - nt) / 256)); }
        else if (i >= 128 && i < 128 + NSTEP) slewMirror[i - 128].store(v);
        else if (i == NSTEP) params[P_SEQLEN]->setValueNotifyingHost(params[P_SEQLEN]->convertTo0to1((float)v));
        else if (i == -2) mirrorSteps(engine.program());
    }
    meter.store(juce::jmax(main.getMagnitude(0, 0, n), meter.load() * 0.8f), std::memory_order_relaxed);
}

/* ------------------------------------------------------------------------------ state --- */
void Ar5chProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    state.setProperty("programName", getProgramName(program), nullptr);   /* (found by name if the list changed) */
    state.setProperty("uiScale", (double)uiScale.load(), nullptr);
    state.setProperty("uiScaleSet", uiScaleSet.load(), nullptr);
    state.setProperty("seqLock", seqLock.load(), nullptr);
    state.setProperty("uiView", uiView.load(), nullptr);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    auto *pg = xml->createNewChildElement("AR5CHPROGRAM");
    programToXml(currentProgram(), *pg);
    copyXmlToBinary(*xml, destData);
}

void Ar5chProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;
    Program p;
    bool hasProg = false;
    if (auto *pg = xml->getChildByName("AR5CHPROGRAM")) {
        hasProg = programFromXml(*pg, p);
        xml->removeChildElement(pg, true);
    }
    auto state = juce::ValueTree::fromXml(*xml);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), (int)state.getProperty("program", 0));
    if (state.hasProperty("programName")) {   /* (a preset added or removed keeps the right one) */
        const auto want = state.getProperty("programName").toString();
        if (getProgramName(program) != want)
            for (int i = 0; i < programCount(); i++)
                if (getProgramName(i) == want) {
                    program = i;
                    break;
                }
    }
    state.removeProperty("programName", nullptr);
    program = juce::jlimit(0, juce::jmax(0, programCount() - 1), program);   /* (never past the list: COMPARE reads it) */
    uiScale = (float)(double)state.getProperty("uiScale", 0.9);
    uiScaleSet = (bool)state.getProperty("uiScaleSet", false);
    seqLock = (bool)state.getProperty("seqLock", false);
    uiView = (int)state.getProperty("uiView", 0);
    midiLearn.load(state, *this);
    apvts.replaceState(state);
    if (hasProg) {
        for (int i = 0; i < NPARAM; i++)
            p.p[i] = (int16_t)value(i);
        applyProgram(p, false);
    }
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<swtdkeep::Face> r0;
    juce::SharedResourcePointer<rvui::UiResources> r1;
};

} // namespace

juce::AudioProcessorEditor *Ar5chProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new Ar5chEditor(*this); }
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new Ar5chProcessor(); }
