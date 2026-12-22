# AR5CH

A free monophonic groove synth plugin in the spirit of the Pioneer DJ Toraiz AS-1: two oscillators with a continuous
shape and a triangle sub, a 24 dB low-pass into a 12 dB high-pass, poly mod, a slider that moves seven destinations at
once, two effects (BBD delay, distortion, ring modulator / chorus, three phasers), an arpeggiator and a 64-step
sequencer with velocity, slides, ties and four locks per step. Three views: PANEL, SOUND, SEQ.

![AR5CH](docs/panel.png)

Download: https://swtdr34mz-afk.github.io

- Windows: VST3, CLAP
- Mac: VST3, AU, CLAP, Standalone (installer)
- Linux: VST3, LV2, CLAP, Standalone

Unofficial and independent - not affiliated with Pioneer DJ, AlphaTheta or Sequential. TORAIZ and AS-1 are their
products.

Build: `cmake -S . -B build && cmake --build build` (JUCE 8 comes from GitHub). Engine tests:
`cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`.
