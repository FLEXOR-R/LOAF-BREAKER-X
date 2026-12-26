# LOAF BREAKER X (VST-X): changelog

## 0.1.4 (26 December 2026)

- **The kick preset FLEXOR 12 is gone**: it was FLEXOR's own kick. A new project starts on GABBER; the other presets are
  as before. Your saved projects and presets keep the kick they had: each holds its own settings.

## 0.1.3 (16 December 2026)

- **No more clicks when slices start close together**: a new slice never takes a voice still fading out (notes played
  together in MIDI ONLY, a key pressed right after a step, an x8 ratchet in DOUBLE past 312 BPM) and a fade starts from
  the level the slice has, even if it is still fading in (the FM-1's rolls fix of 15 December 2026). Everything else sounds
  sample for sample as before.
- **KIL mutes the kicks, the drums or both**: KIL's right-click menu, IT MUTES: THE KICKS (as before), THE DRUMS (the
  snare, hat and clap) or ALL (the FM-1's KIL MUTES). Its FX slot link follows KIL whatever it mutes; BREAK MIX's KICK
  PLAYS and KICK KILLED follow the kicks alone.
- **The DUCK's SPARE: RAISED**: a fifth choice, as the FM-1's: each of the break's kicks, snares and hats is let
  through the duck as far as BREAK MIX raises it (+12 dB: whole, +6 dB: half way, 0 dB or lower: ducked). With BREAK
  MIX not heard, RAISED ducks everything, as OFF.
- **CROSS on BRK MIX SNARE**: a fifth ON, as the FM-1's BRK MIX: the kick gives way only to the break's snares BREAK
  MIX raises (BREAK MIX heard, its SNARE above 0 dB).

## 0.1.2 (15 December 2026)

- **X2, X4 and TRI latched: one on at a time**: latching one turns the other latched one off (its LATCH stays as set);
  one held without LATCH plays over it and leaves it on.
- **BREAK MIX's ACTIVE renamed**: WITH KICK is now KICK PLAYS (the levels heard only while the kicks play) and NO KICK
  is KICK KILLED (only while the kicks are killed), so they no longer read like ON KICK (the FM-1's 0.9.134). The same
  settings: a project keeps its choice.

## 0.1.1 (14 December 2026)

- **BREAK TIME DOUBLE**: the fourth BREAK TIME, the break at twice the tempo: its lane two steps a 16th, each slice at
  twice the speed, the rolls twice as fast; the drums, the kick and the swing stay at the tempo (the FM-1's 0.9.131).

- **WAVETABLE**: DISTO's curve picked from four tables of nine (CLASSIC: the six types and more; FAT, FOLD, DIGITAL),
  POSITION between two neighbouring curves blended, SCAN the place at the hit moving back as the pitch falls. Every
  curve rethought for no aliasing (their steps and jumps rounded, each integral worked out once): all 36 under -88 dB at
  full drive. Its own window (the table's nine curves, the two blended lit, the curve as heard and at the hit), the
  WAVETABLE button on DISTORTION, the main window's DISTO selector going on through WT CLASSIC .. WT DIGITAL. OFF: the
  kick as before, sample for sample.

## 0.1.0 (7 December 2026), the first version

The standalone plugin: LOAF BREAKER's kicks, breaks and drums, no FM-1 behind it, to make tracks in Ableton and
FL Studio. Its own engine, free of aliasing.

### The sound
- **The kick at 8x** (oversampled, anti-aliased by ADAA in double precision): every stage between -79 and -91 dB of
  aliasing flat out, even a saw into the distortion. About 15 % of a core with absolutely everything on.
- **The KICK editor**: the whole kick in one window, sorted by what each setting does (pitch, body and click, the tail
  over time CLASSIC CLEAN DIRTY CHOP, DRIVE ENV, harmonics, sample layer, PRE EQ, the distortion and its six types,
  SUB SPLIT, KICK EQ).
- **SCULPT**: the GRIT layer (noise in the body) and SYNTH (a saw or a square on the kick's pitch), SCREAM, WRECK (OCT
  RING SUB DIODE TAPE BIAS), MB DRIVE in three bands. Off, the kick is identical to the sample.
- **Kick memories M1-M8**, and each pattern plays its own.
- **The drums' lab**: SNAP, DROP / METAL / SPREAD, a CLAP in the snare, NOISE on the hat, a BODY under the clap, GATE;
  presets per drum (909, DNB TIGHT, ROLLER, FAT, AMEN SNAP, CROSS, GABBER...), picked by ear.
- **FX**: four slots (REVERB, a tempo-synced ping-pong DELAY, FILTER with MOVE, PHASER, CHORUS, COMP), each on the
  BREAK, the DRUMS, the KICK or the whole MIX.
- **BREAK MIX**, **CROSS**, **DUCK** with SPARE (the break's snares and/or hats spared), **BREAK TIME** (NORMAL, HALF,
  HALF FAST), the break's DJ filter and **DRUM FLT**, a look-ahead true-peak limiter.

### The break and the sequencer
- One sequencer for the break and the drums: BREAK, B.KICK B.SNARE B.HAT (the Slice Map), B.FX, KICK SNARE HAT CLAP;
  each lane 1 to 64 steps, each step its velocity, chance, pitch, ratchet; 16 patterns.
- **Each pattern its break** (changed right on its first step), **SPLIT** (its bars 2 and 4 from another break).
- **CHAOS**: the break varied by role, the same variation every loop (or a new one with EVOLVE), PRINT into the
  pattern. **SHRED**: a move at the bar's end (STUTTER, DRILL, REVERSE, TAPE STOP, OCT UP, SNARE RUSH).
- **BUILD and DROP**: rolls faster and faster and/or RISE, a GAP, the DROP onto any pattern.
- **UNDO / REDO** of every pattern edit (Ctrl/Cmd+Z).
- Imports: breaks and samples dropped anywhere, kept in the DAW's project.

### Live
- **Twelve black keys**, laid out as your FLEXOR LAYOUT, each an FM-1 function: the rolls (and when they start), REV
  HLF FRZ GAT VNL DUB RND KBR (CUT or FADE) BMX CHS, KIL (linked to an FX slot), X2 X4 TRI, BLD, SHR, and the ARP's
  effects: RISE DIVE RADIO JET PAN BOOM CRUSH LO-FI DIST RING CHOP PUMP. Held or latched, MIDI notes 16 to 27.
- **The FM-1 as a controller**: VST-X speaks the firmware's CONTROLLER mode. PLAY, the keys, the encoders, MASTER drive
  VST-X, its LEDs follow.

### In the DAW
- MIDI sample-accurate, the host's tempo followed even when stopped, DAW MODE (CLIP GATE, MIDI ONLY), the pattern
  dragged out as a MIDI clip, presets as files, loudness (LUFS, true peak), separate KICK, DRUMS, BREAK outputs, the
  latency reported.

### The windows
- A picture for every effect: PRE EQ and KICK EQ (grab the points with the mouse), the distortion, the SUB, CROSS,
  DUCK, the filters, BREAK MIX, MASTER, CHAOS, SHRED, BUILD, FX, SCULPT, each drum, and the KEYS window: the twelve
  keys drawn live.
