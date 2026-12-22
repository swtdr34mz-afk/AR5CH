# HANDOFF - AR5CH

## Stand (22.12.2026)
- Vorbild: Pioneer DJ / DSI Toraiz AS-1 (Bedienungsanleitung und Fotos lagen vor). Mono, kein MPE.
- Engine (dsp/): Stimme aus PROBLEM 6 (gemessene Huellkurven und LFO-Rate), eigene Mono-Engine in C++. LPF vor HPF wie im
  Blockschaltbild. Effekte in dsp/Fx.h. Tests: tests/engine_tests.cpp.
- GUI (src/PluginEditor.cpp, src/ui/Parts.cpp): drei Ansichten PANEL | SOUND | SEQ, 1400 x 880, Eisblau.
- ATTACK und DECAY/REL auf dem Panel verschieben beide Huellkurven um die programmierten Werte (P_EATT, P_EDEC, Mitte = 0).
- Eigenes gegenueber dem Original: vier Locks pro Step (Cutoff, Resonance, Decay, Slider), Seq Start per Taste/Host,
  Gate Length, VCM, FINISH.
- Vom Original weggelassen: Quick Programs, Alternate Tunings, SysEx.
- Tooltips und Manual kommen aus docs/manual-entry.py (Werkzeuge: tools/manuals der Homepage).

## Offen
- Urteil zu Klang und Look (PR mit hold + test: nur Windows-Build).
- Fuer den Release: Label test und hold weg (Mac + Linux bauen dann), Homepage-Karte + Manual, Icon RSCH.

## Werkzeuge
- Bilder: AR5CH_VIEW=0|1|2 [AR5CH_PLAY=1] Ar5chShot out.png 1.5 3
- Standardtest: AR5CH_STANDARDTEST=1 Ar5chShot (braucht einen Fenstermanager, z. B. openbox in xvfb)
