# LOAF BREAKER X: notes for Claude sessions

FLEXOR's plugin of its own (7 Dec 2026, FLEXOR: "une VST qui n'est pas en lien avec la machine FM1 ... fini les
soucis d'aliasing ... complètement indépendante ... un fonctionnement et un visuel un peu plus digeste", keeping
LOAF BREAKER's identity and sound). His choices: a new private repository, the engine rethought from scratch, a first
version "le cœur jouable" (kick, break slices, drums, sequencer, a simple window). Not the FM-1's VST
(FLEXOR-R/loaf-breaker-vst, the firmware run as a plugin): nothing of the firmware's code here.

## Layout

- `Source/engine/` plain C++17, no JUCE, at the host's rate: Dsp.h (biquad, SVF, Down4: 4x to 1x, a 127-tap Kaiser
  FIR), Kick.h (the voice at 4x; its shapes anti-aliased by their antiderivatives, `f` / `F`, ADAA1: a new shape needs
  both), Drums.h (SNARE HAT CLAP; the hat's squares PolyBLEP), Breaks.h (32 even slices, two voices cross-faded 3 ms,
  Hermite, a lowpass when played faster), Engine.h (the pattern, the clock: the host's ppq to the sample, or its own;
  rolls, kills, the DJ filter, DUCK), Presets.h (kicks, patterns), Wav.h.
- `Source/plugin/`: PluginProcessor (parameters in APVTS, patterns in the state as hex, MIDI 36 38 42 46 39, 48-79
  slices), PluginEditor (one window 1120 x 720, scaled; LOAF LORD's colours, the FM-1's drum colours DR_COL).
- `tests/render.cpp` (the engine: every pattern, uneven blocks, a host loop, a stop, a tempo change; the grid to the
  sample; aliasing of every shape, measured between the harmonics with a Blackman-Harris window), `tests/snap.cpp` (the
  plugin through processBlock with a playhead, its state, a picture of its window: docs/window.png).
- Breaks: Resources/breaks/bN.wav and index.txt (`n|NAME|BPM|BARS`), from the firmware's bank (AMEN10 135, UPDOWN
  165, AMEN19 172, FOCUZ 175, DETEST 175, AMEN14 175).

## Rules

- Nothing allocates or locks in the audio thread (processBlock reads cached parameter pointers).
- Every shape's aliasing measured by lbx_render stays under -70 dB; keep it so.
- CI: main is a TEST (draft pre-release lbx-test), release a release (VERSION). Give FLEXOR the download link.
