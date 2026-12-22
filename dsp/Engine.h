/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
/* AR5CH's engine: PROBLEM 6's voice (its measured envelopes and LFO, its oscillators and filters) as a monosynth.
 *
 *   OSC 1, 2    triangle - saw - pulse without a step, pulse width; band-limited (16-point BLEP / BLAMP); OSC 1 hard
 *               synced to OSC 2; OSC 2 with LOW FREQ and without the keys; a triangle sub an octave under OSC 1; noise
 *   LPF, HPF    24 dB resonant into 12 dB resonant; four saturating stages solved without a delay, self-oscillating
 *   ENV         two ADSR with RC curves; EATT / EDEC move both envelopes' times at once (the panel's two knobs)
 *   LFO         five shapes, 0.08 to 350 Hz or synced; six destinations
 *   MODULATION  the filter envelope and OSC 2 (audio rate) to OSC 1's pitch, shape, width and both cutoffs
 *   SLIDER      one strip, seven amounts, each its own way
 *   FX 1 / 2    BBD delay, distortion, ring modulator / chorus, three phasers; a true bypass
 *   ARP, SEQ    five orders over three octaves; 64 steps with velocity, slew, ties, rests and four locks a step
 *   clock       the host's tempo and bar, or the internal tempo
 *
 * The filter runs at twice the rate below 70 kHz. All calls from the audio thread. */
#pragma once
#include "Dsp.h"
#include "Params.h"

namespace ar5
{
class Engine
{
public:
    Engine();
    ~Engine();
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;
    void prepare(double sampleRate);
    void setProgram(const Program &p);
    const Program &program() const { return prog; }
    void setParam(int p, int v);
    void setStep(int i, int v);
    void setStepVel(int i, int v);
    void setStepSlew(int i, int v);
    void setStepLen(int i, int v);               /* 0, 5..100, LEN_OVER */
    void setStepLock(int k, int i, int v);
    void setVcm(float amount);
    void setFinish(bool on) { finishOn = on; }
    /* MIDI (every channel plays the one voice) */
    void noteOn(int ch, int note, float vel);
    void noteOff(int ch, int note);
    void bend(int ch, float v);                  /* -1..1 */
    void modWheel(int ch, float v);              /* 0..1: more LFO */
    void pressure(int ch, float v);              /* 0..1 */
    void cutoffCC(int ch, float v);              /* CC 74, 0..1: the cutoff around its knob */
    void sustain(int ch, bool on);
    void allOff();
    void panic();
    /* the panel's buttons. PLAY starts and stops the sequence; REC records it from the keys, step by step; REST, TIE
       write a step while recording, SLEW marks the last one written; CLEAR empties the sequence; RESTART jumps to its first step */
    enum Button { B_PLAY, B_REC, B_REST, B_TIE, B_SLEW, B_CLEAR, B_RESTART };
    void button(int b);
    /* the host's transport. It stops: the sequence, the arpeggio and what HOLD keeps stop with it, at once; a sequence that
       PLAY had started waits (seqWaiting) and goes on when the host starts again */
    void host(bool playing, double ppq, double bpm);
    bool seqWaiting() const { return waitShow; }
    void render(float *L, float *R, int n);
    /* for the panel's lights and display */
    float envLed() const { return envShow; }
    float lfoLed() const { return lfoShow; }
    bool gateLed() const { return gateShow; }
    bool seqRunning() const { return runShow; }
    bool recording() const { return recShow; }
    int stepShown() const { return stepShow; }   /* the step playing (or the one to record), -1 none */
    float beat() const { return beatShow; }      /* 0..1 through the quarter note */
    int lineNote() const;                         /* the note sounding now (-1 none) */
    /* what recording changed (the processor copies it into the program it keeps): -1 nothing more, 0..63 a step's note,
       64 the length, 128 + i step i's slew, -2 all cleared */
    int takeStepChange(int &value);
    struct Impl;

private:
    Program prog;
    float sr = 44100.0f;
    bool finishOn = true;
    float envShow = 0.0f, lfoShow = 0.0f, beatShow = 0.0f;
    bool gateShow = false, runShow = false, recShow = false, waitShow = false;
    int stepShow = -1;
    Impl *d = nullptr;
};
} // namespace ar5
