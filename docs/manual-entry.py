# AR5CH's entry for the homepage's tools/manuals/content.py (the live copy is there).
# ============================================================================================================ AR5CH ===
M['ar5ch'] = manual('ar5ch', 'AR5CH',
    'A monophonic groove synth in the spirit of the Pioneer DJ Toraiz AS-1: two oscillators with a triangle sub, a 24 dB low-pass into a 12 dB high-pass, poly mod, two effects, a slider that moves seven things at once, thirteen pads and a 64-step sequencer with slides and locks.',
    'Hi. I\'m <b>P0TI</b>. One voice. One. You press a key, it plays that key. Finally someone who respects my workload.',
    [{'no': 'STEP 1', 'title': 'Load it', 'text': 'Put AR5CH on an instrument track. It\'s under the maker <b>swtdr34mz</b>. No keyboard? Play the pads.'},
     {'no': 'STEP 2', 'title': 'Press PLAY', 'text': 'Pick <b>SIG Nachtschicht</b> in the display and press <b>PLAY</b>. While it runs, play a key: the whole sequence moves there.'},
     {'no': 'STEP 3', 'title': 'Push the SLIDER', 'text': 'The strip on the left. Up it goes, and the filter with it. Let go: back down. <b>LATCH</b> keeps it where you leave it.'}],
    [S('PANEL', 'The panel', 'blue', 'panel', 'The box as it stands on the table. PANEL, SOUND and SEQ at the top switch the view.', [
        ['VIEW PANEL', 'The box itself: knobs, slider, pads.'], ['VIEW SOUND', 'Every parameter, section by section.'], ['VIEW SEQ', 'The 64 steps as a roll.'],
        ['PROGRAM', 'The programs. With SHIFT ten at a time.'], ['PROGRAM BACK, PROGRAM NEXT', 'The program before; the next one.'], ['SAVE', 'Keeps the sound and its sequence as a program of your own.'],
        ['PARAM', 'Walks through every parameter. With SHIFT from category to category.'], ['VALUE', 'Changes the parameter in the display.'], ['DISPLAY', 'What you touched last. Click it for the programs.'],
        ['SHIFT', 'The second functions, printed black on grey. Click it on, click it off.'], ['EDIT', 'Over to the SOUND view. With SHIFT: save.'], ['VOLUME', 'The last knob before the outside world.'],
        ['ATTACK (BOTH)', 'Both envelopes at once, faster or slower than programmed. Middle: as programmed.'], ['DECAY/RELEASE (BOTH)', 'The same for decay and release. Left: tight. Right: long.']]),
     S('SLIDER', 'The slider', 'cyan', 'slider', 'One finger, seven destinations, each with its own amount and direction.', [
        ['SLIDER', 'Touch it and it moves everything you gave it. Let go and it drops back.'], ['SLIDER LATCH', 'It stays where you leave it.'],
        ['SLIDER > OSC 1 FREQ, SLIDER > OSC 2 FREQ', 'Oscillator 1\'s pitch, up to two octaves either way; oscillator 2\'s pitch.'], ['SLIDER > LPF CUTOFF, SLIDER > HPF CUTOFF', 'Opens the low-pass, or closes it; the same for the high-pass.'],
        ['SLIDER > LFO AMOUNT', 'More LFO, or less.'], ['SLIDER > FX 1 MIX, SLIDER > FX 2 MIX', 'Brings effect 1 in; brings effect 2 in.']]),
     S('OSC', 'The oscillators', 'orange', 'osc', 'Two of them. The shape runs from triangle over saw to pulse without a step.', [
        ['OSC 1 FREQ, OSC 2 FREQ', 'The pitch in semitones; the same for oscillator 2.'], ['OSC 1 SHAPE, OSC 2 SHAPE', 'Triangle, saw, pulse and everything between; the same for oscillator 2.'],
        ['OSC 1 PULSE WIDTH, OSC 2 PULSE WIDTH', 'The pulse\'s width, nothing left at either end; the same for oscillator 2.'], ['OSC 1 SYNC', 'Oscillator 1 starts over every time oscillator 2 does. Then move oscillator 1\'s pitch.'],
        ['OSC 2 FINE', 'Up to a quarter tone either way. A little is thick.'], ['OSC 2 KEY FOLLOW', 'Off: oscillator 2 stays on one pitch, whatever you play.'], ['OSC 2 LOW FREQ', 'Oscillator 2 becomes a second LFO. You don\'t hear it, you hear what it does.'],
        ['SLOP', 'How badly the two keep their tuning.']]),
     S('MIXER', 'The mixer', 'yellow', 'mixer', 'What goes into the filter.', [
        ['OSC 1 LEVEL, OSC 2 LEVEL', 'Oscillator 1; oscillator 2.'], ['SUB LEVEL', 'A triangle an octave under oscillator 1. Weight without noise.'], ['NOISE LEVEL', 'White noise.']]),
     S('FILTER', 'The filters', 'purple', 'filter', 'The low-pass first, then the high-pass, as in the original.', [
        ['LPF CUTOFF, HPF CUTOFF', 'Bright or dark; fat or thin.'], ['LPF RESONANCE, HPF RESONANCE', 'Whistles at the cutoff, and sings in tune at the top; the high-pass\'s own peak.'],
        ['LPF KEY AMOUNT, HPF KEY AMOUNT', 'Higher keys open it: off, half, full; the same for the high-pass.'], ['LPF VELOCITY, HPF VELOCITY', 'Hit harder, the envelope opens it further; the same for the high-pass.']]),
     S('ENV', 'The envelopes', 'green', 'env', 'One for the filters, one for the level.', [
        ['LPF ENV AMOUNT, HPF ENV AMOUNT', 'How far the filter envelope moves the low-pass, up or down; the high-pass.'],
        ['FILTER ATTACK, FILTER DECAY, FILTER SUSTAIN, FILTER RELEASE', 'Rises; falls; where it stays; how it goes when you let go.'], ['AMP ENV AMOUNT', 'How loud the envelope gets.'], ['AMP VELOCITY', 'Hit harder, louder.'],
        ['AMP ATTACK, AMP DECAY, AMP SUSTAIN, AMP RELEASE', 'Fades in; falls; the held level; rings out.']]),
     S('LFO', 'The LFO', 'red', 'lfo', 'From a slow breath to 350 Hz.', [
        ['LFO FREQ', 'How fast. With SYNC in notes. RANDOM at the very top is white noise.'], ['LFO SYNC', 'In time with the clock. Every new phrase starts it over.'], ['LFO SHAPE', 'Triangle, two saws, square, random.'], ['LFO AMOUNT', 'How much. On the PANEL: SHIFT and the LFO knob. The mod wheel adds to it.'],
        ['LFO > OSC 1 FREQ, LFO > OSC 2 FREQ', 'Vibrato on oscillator 1; on oscillator 2.'], ['LFO > OSC 1+2 PW', 'Moves both pulse widths.'], ['LFO > LPF CUTOFF, LFO > HPF CUTOFF', 'Wobbles the low-pass; the high-pass.'], ['LFO > VCA', 'Tremolo.']]),
     S('MODULATION', 'Modulation', 'blue', 'mod', 'The old poly mod: two sources, five destinations. This is where it gets strange.', [
        ['MOD FILTER ENV AMOUNT', 'The filter envelope as a source.'], ['MOD OSC 2 AMOUNT', 'Oscillator 2 as a source, at audio rate: bells, growls, damage.'], ['MOD > OSC 1 FREQ, MOD > OSC 1 SHAPE, MOD > OSC 1 PW', 'Bends oscillator 1\'s pitch; its shape; its pulse width.'], ['MOD > LPF CUTOFF, MOD > HPF CUTOFF', 'Moves the low-pass; the high-pass.']]),
     S('AFTERTOUCH', 'Aftertouch', 'cyan', 'touch', 'Press harder after the note.', [
        ['AFTERTOUCH AMOUNT', 'How much, and which way.'], ['AFTERTOUCH > OSC 1 FREQ, AFTERTOUCH > OSC 2 FREQ', 'Oscillator 1\'s pitch; oscillator 2\'s.'], ['AFTERTOUCH > LPF CUTOFF, AFTERTOUCH > HPF CUTOFF', 'The low-pass; the high-pass.'], ['AFTERTOUCH > VCA', 'The level.'], ['AFTERTOUCH > LFO AMOUNT', 'More LFO.']]),
     S('FX', 'The effects', 'purple', 'fx', 'Two in a row. Off means off: the signal goes round them.', [
        ['EFFECTS', 'Both on or off.'], ['FX 1 TYPE', 'A dark tape-ish bucket brigade delay, a distortion, a ring modulator.'], ['FX 1 MIX, FX 2 MIX', 'From dry to all effect; the same for effect 2.'],
        ['FX 1 PARAM 1', 'The delay\'s time, the drive or the ring\'s pitch.'], ['FX 1 PARAM 2', 'The repeats, the tone, or whether the ring follows the keys.'], ['FX 1 SYNC', 'The delay in notes instead of milliseconds.'],
        ['FX 2 TYPE', 'Chorus and three phasers: sharp, soft, and one after an old floor box.'], ['FX 2 RATE', 'How fast it turns.'], ['FX 2 DEPTH', 'How far it goes.']]),
     S('KEYS', 'Playing', 'yellow', 'keys', 'How one voice deals with ten fingers.', [
        ['PADS', 'Thirteen of them. Lower on the pad is harder. Slide across them for legato.'], ['OCTAVE DOWN, OCTAVE UP', 'The pads an octave down; an octave up. With SHIFT in semitones.'], ['PAD SCALE', 'The eight front pads play one of 21 scales. The dark ones then keep quiet.'],
        ['KEY MODE', 'Which key wins: lowest, highest, last. RETRIG fires the envelopes with every new note.'], ['PITCH BEND RANGE', 'Up to an octave.'], ['HOLD', 'Notes stay after you let go. While recording: TIE.'],
        ['GLIDE', 'Slides from note to note.'], ['GLIDE RATE', 'How long the slide takes.'], ['GLIDE MODE', 'Fixed rate: far takes longer. Fixed time: always the same. A: only from a note that reaches into the next.']]),
     S('SEQ', 'The sequencer', 'orange', 'seq', 'Sixty-four steps, saved with every program.', [
        ['SEQUENCER RECORD', 'Then play note after note: each becomes a step. HOLD writes a tie, ARP a rest.'], ['SEQUENCER PLAY', 'Runs it. Play a key and it moves there. Stops and starts with your DAW. With SHIFT: LOCK SEQ.'], ['LOCK SEQ', 'Change the program, keep the sequence running.'],
        ['STEPS', 'Click for a note, click it again for a rest. Drag a note\'s end: longer, shorter; into the next note and GLIDE slides. Ctrl (Mac: Cmd): click marks a note, a frame many, an empty spot all.'], ['LEGATO', 'Draws the marked notes (or all) into the next: with GLIDE on they slide. Again: back to GATE.'], ['MARK ALL', 'Marks every note, or none. Marked notes move and stretch together.'], ['TIE', 'While recording: the note before rings on.'], ['REST', 'While recording: a step of nothing.'],
        ['VELOCITY LANE', 'How hard each step hits.'], ['LOCK LANE', 'Draw a value: this step sets the control for itself. Double-click takes it off.'], ['PAGE', 'Sixteen steps of the sixty-four.'], ['FOLLOW', 'The page goes where the sequence is.'], ['CLEAR', 'Twice: all steps gone.'],
        ['SEQ LENGTH', 'One to sixty-four steps.'], ['GATE LENGTH', 'How long each step sounds, unless you drew its length. All the way up: GLIDE slides from step to step.'], ['SEQ START', 'By the PLAY key, by a held key, or with the host.']]),
     S('CLOCK', 'Arp and clock', 'grey', 'clock', 'In time with your song, or not.', [
        ['ARP', 'Hold a chord, it plays the notes one by one. While recording: a rest.'], ['ARPEGGIATOR', 'Hold a chord, it plays the notes one by one.'], ['ARP MODE', 'Up, down, both, random, or as you pressed them.'], ['ARP RANGE', 'One to three octaves.'], ['TIME DIVIDE', 'How long a step is. Two of them swing.'],
        ['CLOCK', 'The tempo. Turning it switches to the internal clock. With SHIFT: the divide.'], ['CLOCK TAP', 'Three taps or more set the tempo. With SHIFT: from the top.'], ['TEMPO', 'The internal clock\'s, 30 to 250 BPM.'], ['INTERNAL CLOCK', 'Ignores the host\'s tempo.'],
        ['MASTER TUNE', 'Up to a semitone either way.'], ['VCM', 'This voice\'s own small character, as from real parts.'], ['FINISH', 'A console at the very end. On, unless you object.'], ['PHONE', 'Your phone as a remote.']])],
    [{'icon': 'zoom', 'title': 'Section zoom', 'text': 'Switch it on in the <b>?</b>, then click a section\'s name. <kbd>Esc</kbd> goes back.'}, SIZE, PHONE],
    [{'icon': 'ear', 'warn': True, 'title': 'RES at full, noise, delay feedback', 'text': 'A singing filter into a delay that feeds itself. It gets loud. Turn down first.'}, LOST, SAVEIT],
    [{'summary': 'The signal, left to right', 'rows': [['OSC 1, OSC 2, sub, noise', 'Into the mixer'], ['LPF', '24 dB, sings at the top'], ['HPF', '12 dB'], ['VCA', 'The amp envelope'], ['FX 1, FX 2', 'One after the other'], ['FINISH', 'A console, then a soft guard at -3 dB']]},
     {'summary': 'What a step can lock', 'rows': [['CUTOFF, RES', 'The low-pass'], ['DECAY', 'Both envelopes\' decay'], ['SLIDER', 'As if you had touched it for one step']]}],
    env='adsr', sec_text='The panel first, then the whole voice, then the steps.',
    disclaimer='AR5CH by swtdr34mz. Unofficial and independent - not affiliated with Pioneer DJ, AlphaTheta or Sequential; TORAIZ and AS-1 are their products.')
