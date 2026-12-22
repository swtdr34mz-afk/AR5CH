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

- Rueckmeldung 1 (22.12.2026), umgesetzt: Oszillator waermer/dichter (gemessen gegen PROBLEM 10: hot(), topS/bodyS, VCA-Rundung,
  FINISH ohne Exciter/Luft); Stopp der DAW haelt PLAY-Sequenz, Arp und HOLD sofort an (Engine::host, seqWaiting: PLAY glimmt und
  laeuft mit der DAW wieder los); Notenlaengen (Program::len, LEN_OVER = in die naechste Note: gebunden, GLIDE gleitet);
  im SEQ markieren (Strg), Enden ziehen, MARK, LEGATO; Staubkoerner und zwei Staubhaerchen.
- Eigene Tastenkuerzel im Plugin absichtlich keine: das Fenster soll der DAW die Leertaste nicht wegnehmen.

## Endpruefung (22.12.2026)
- Behoben: LED am Slider, Glow im SOUND-Slider, Kontrast (Velocity-Zahlen, Pad-Namen), Abstaende, Staub auf Aufkleber und Mulden,
  RESTART bei laufender DAW, LATCH aus laesst den Slider fallen, Rechtsklick auf CLOCK, "FX ON".
- Bewusst so gelassen: Abnutzung der Regler dezent; die Laenge einer Aufnahme meldet der Audio-Thread dem Host.

## Offen
- 1.0 ist raus (22.12.2026): Windows, Mac, Linux, Homepage-Karte, Manual, Discord. Nichts Offenes.
- Nicht geprueft: in einer echten DAW, Vergleich mit einem echten AS-1.

## Werkzeuge
- Bilder: AR5CH_VIEW=0|1|2 [AR5CH_PLAY=1] Ar5chShot out.png 1.5 3
- Standardtest: AR5CH_STANDARDTEST=1 Ar5chShot (braucht einen Fenstermanager, z. B. openbox in xvfb)
