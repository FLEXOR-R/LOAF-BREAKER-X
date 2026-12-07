<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/FLEXOR-R/loaf-breaker/loaf/docs/img/banner.png">
    <img alt="LOAF BREAKER" src="https://raw.githubusercontent.com/FLEXOR-R/loaf-breaker/loaf/docs/img/banner-light.png" width="340">
  </picture>
</p>

# LOAF BREAKER X

Hardcore kicks, chopped breaks and drums, as a plugin of its own (VST3 and Standalone; AU on a Mac). LOAF BREAKER's
sound and look, rebuilt for a computer: no FM-1 inside, nothing to connect.

- **The kick** runs at four times the host's rate, and every distortion (CLIP, TANH, FOLD, RECT, TUBE, CRUSH) is
  anti-aliased on top of that (ADAA): pushed to the maximum, what folds back stays 84-91 dB down in what you hear. PRE EQ into the distortion,
  SUB SPLIT to keep the lows clean, the kicks as the FM-1's (FLEXOR 12, TERROR, SPINE, GABBER ...), your own kick
  sample as a layer through it all.
- **One click from a curve**: small buttons open floating windows (PRE EQ, KICK EQ, DISTO, SUB SPLIT, CROSS, DUCK,
  FILTER, each drum), each showing what it changes as a curve whose points you drag; EDIT KICK opens the whole kick:
  its wave, pitch and level curves, PRE EQ, distortion, sub split and KICK EQ in sight at once.
- **One sequencer for the break and the drums**: BREAK (which slice), B.KICK B.SNARE B.HAT (a kick, a snare, a hat of
  the break: each slice's role is worked out, and you can change it), B.FX (REV TAPE OCT+ OCT- CUT RISE DIVE), KICK
  SNARE HAT CLAP. Every lane its own length (1-64 steps), every step its velocity, chance, pitch, ratchet; 16
  patterns, picked by MIDI notes 0-15 from the DAW. It follows the host's position to the sample.
- **Your sounds**: drop a break (WAV, AIFF, FLAC, OGG, MP3) anywhere, a sample on KICK, SNARE, HAT or CLAP; they are
  kept inside your project.
- **SHRED** (in the CHAOS window, or an SHR key): a fill at the end of a bar, every 1, 2, 4, 8 bars or when the key
  asks, a quarter, half or whole bar long: STUTTER (1/32), DRILL (1/64), REVERSE (the slices backwards and turned
  round), TAPE STOP, OCT UP, SNARE RUSH (the break's snares x2 then x3). The CHAOS window marks where they fall.
- **BUILD and DROP** (the BUILD button, or a BLD key; MIDI too): from the next bar, BARS long (1, 2, 4), the break's
  rolls faster each part (1/8, 1/16, 1/32) and / or RISE climbing, the drums kept or quiet, a GAP of silence (1/16 to a
  bar), the DROP on the same pattern, the next or any, from its start. Its window draws the build and where it is.
- **The DUCK's SPARE** (the DUCK window): the break's snares, hats or both left whole under the kick, the rest
  ducked.
- **Each pattern its break** (the BREAK lane's right click: THIS PATTERN'S BREAK): a pattern plays the BREAK
  selector's break or one of its own, switched on its first step; the window shows the edited pattern's break (its
  slices, roles, BARS, BPM), the selector then changes that one, and the lane says OWN.
- **SPLIT** (the BREAK lane's right click): a pattern's bars 2 and 4 from another break, at the tempo, with that
  break's own Slice Map (B.KICK B.SNARE B.HAT find its kicks, snares, hats); the lane shows A+B.
- **UNDO / REDO** of the patterns: the arrows by the MIDI chip, Ctrl / Cmd + Z, Ctrl / Cmd + Shift + Z or Ctrl + Y;
  every edit (steps, lanes, PICK, a pattern's kick, CLEAR, PASTE, CHAOS's PRINT), a drag one step, 200 kept.
- **Kick memories**: M1-M8 in the KICK editor (a click puts a memory back on the knobs, a right click stores the knobs
  in it); each pattern plays the knobs' kick or a memory (the KICK lane's right click: THIS PATTERN'S KICK), switched as
  the pattern comes in: a track's patterns, each its own kick.
- **The drums' lab** (a drum's name opens it): PRESET (909, DNB TIGHT, ROLLER, FAT, AMEN SNAP, CROSS, GABBER for the
  snare; 909, TIGHT, METAL, DNB, HISS for the hat; 909, TIGHT, BIG, CROSS for the clap), SNAP (a crack on the hit),
  the snare's DROP, the hat's METAL, the clap's SPREAD; a CLAP in the snare, NOISE on the hat, a BODY under the clap;
  GATE (cut after 20-400 ms).
- **FX** (the FX button in MIX): four slots, each REVERB (SIZE, DAMP, PRE-DELAY), DELAY (on the tempo, ping-pong:
  TIME 1/16 to 3/4, FEEDBACK, TONE), FILTER (CUTOFF, RESO, MOVE over two bars), PHASER, CHORUS or COMP (THRESHOLD,
  RATIO, RELEASE, made up by half), on the BREAK, the DRUMS, the KICK (stereo then) or the whole MIX before the
  limiter; REVERB, DELAY, CHORUS as sends, the others MIX. Each slot drawn: the decay, the echoes, the curve.
- **SCULPT** (the SCULPT button by EDIT KICK): the layers GRIT (noise in the body: DECAY, TONE) and SYNTH (a saw or
  square on the kick's own pitch, an octave under, on it or over), into the distortion with the body; SCREAM, a second, harder stage after the distortion; WRECK (OCT the
  octave up, RING at 1x-8x the kick's own pitch, SUB an octave down, DIODE, TAPE, BIAS; AMOUNT, TONE, MIX); MB DRIVE, the
  kick in three bands (LOW under SPLIT, MID to 5x it, HIGH), each driven. All anti-aliased like the distortion; the
  window draws the kick with and without them.
- **CHAOS** (the CHAOS button by BREAK MIX): the break varied, each step another slice of its own role (a snare for
  a snare), turned round or rolled; AMOUNT, REVERSE, ROLLS, SEED; EVOLVE (the same every loop, or a new variation every
  1, 2, 4, 8 loops, counted from the DAW's position: the same in every playback); TARGET (ALL, NO KICK, SNARES, HATS);
  WHERE (EVERYWHERE, EVEN BARS, LAST BEAT, LAST BAR, OFFBEATS); heard ALWAYS or ON THE CHS KEY. Its window draws each
  step as it will play; PRINT writes it into the pattern (to edit by hand), UNDO takes it back.
- **BREAK TIME** (TIME by the break's BPM): NORMAL; HALF, the break at half the tempo (a slice every other 16th, its
  lane in its own 16ths) while the drums keep it; HALF FAST, the lane at the tempo, one step in two heard. **DRUM FLT**
  (MIX): the drums' DJ filter, a lowpass left, a highpass right.
- **The FM-1 as a controller** (the FM-1 button in the header): VST-X speaks the firmware's CONTROLLER mode (0.9.79),
  channel 16 both ways. Route the FM-1's MIDI into VST-X and VST-X's MIDI out to the FM-1 (Ableton: a MIDI track from
  the FM-1 into VST-X, another from VST-X to the FM-1; FL Studio: the plugin's MIDI output port; the Standalone: its
  MIDI input and output). The FM-1 goes quiet and becomes VST-X's hands: PLAY plays / stops (when the DAW doesn't),
  the white keys the slices, the black keys and REC the twelve black keys (their LATCH as set), SEL + a white key a
  pattern, OCT- / OCT+ the pattern before / after, ENV a BUILD, SEQ a SHRED fill; SELECT the tempo, ALGORITHM the break,
  PRESETS the kick's preset, K1 the break's filter, K2 the DUCK, K3 the DRIVE, K4 the DISTO, MASTER VST-X's master.
  Its LEDs follow: PLAY, the slice sounding, the key held, the black keys on. Turned off (or VST-X closed): the FM-1
  is itself again within 3 s. The button reads FM-1 ... until the machine answers, FM-1 ON once it does.
- **Black keys**: twelve keys under the sequencer, each a LOAF BREAKER function picked by a right click: R8 R16
  R32 (rolls), REV, HLF (half speed, the break crawls on), FRZ (the place frozen), GAT, VNL (vinyl stop), DUB (a 3/16
  echo), RND, KBR (the break out), BMX (BREAK MIX on), KIL (the kicks out), X2 X4 TRI (the kicks doubled, every step,
  triplets), CHS (CHAOS on / off), and the ARP's effects on the break: RISE (a highpass climbing over a bar,
  back over a quarter once let go), DIVE, RADIO, JET, PAN, BOOM, CRUSH, LO-FI, DIST, RING, CHOP, PUMP (the ARP's DUCK). Each held, or latched (a press on, a press off: TRI X4
  X2 CHS KIL KBR to start; the keys as the FM-1's FLEXOR LAYOUT). A key's right click has its function's settings: when the rolls start (the next 16th, at
  once, the next 8th, the next beat), KILL BREAK's CUT or FADE, KIL's LINK to an FX slot (off while the kicks are
  killed, or on only then: the break's bass kept when the kicks go); MIDI notes 16-27 hold keys
  1-12 from the DAW. SEE THEM (under BLACK KEYS) opens the twelve as cards, each its function drawn live (a roll's
  rhythm, RISE's filter where it is, an envelope, the echoes, the kicks it adds), a click plays it, a right click its job. With the break's DJ filter and the DUCK.
- **Clean at any speed**: breaks are read through a windowed sinc whose cutoff follows the speed (sped up or pitched
  up, nothing folds back); KEEP PITCH plays a 135 BPM break at 230 without going up; the output's ceiling is a
  look-ahead limiter (no clipping), its latency told to the DAW; KICK, DRUMS and BREAK on outputs of their own.

- **In the DAW** (Ableton, FL Studio): it follows the host's tempo and position to the sample, MIDI notes land on
  their own sample. DAW MODE: OFF; CLIP GATE (heard while a clip sends notes, quiet a bar after the last: the plugin
  plays along with your arrangement); MIDI ONLY (the notes play everything, the pattern stays quiet). MIDI: the
  chip next to PICK, dragged into the DAW, is the pattern as a clip (1-8 bars), which MIDI ONLY plays back as the
  sequencer would. Notes: 0-15 the patterns, 36 kick, 38 snare, 42 hat, 46 open hat, 39 clap, 48 up the slices.
  PRESETS (Documents / LOAF BREAKER X / Presets), every knob automatable, the loudness (LUFS short-term, integrated,
  true peak) beside the meter.

What comes next: [docs/ROADMAP.md](docs/ROADMAP.md).

![The window](docs/window.png)

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release        # JUCE 9.0.6 is fetched (or -DJUCE_DIR=...)
cmake --build build --target LoafBreakerX_VST3 LoafBreakerX_Standalone
build/lbx_render Resources/breaks out                  # the engine's checks
```

CHOPPAH (profikid) and the FM-1 firmware LOAF BREAKER are where this comes from. Barlow Condensed: SIL OFL.
