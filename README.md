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
- **One sequencer for the break and the drums**: BREAK (which slice), B.KICK B.SNARE B.HAT (a kick, a snare, a hat of
  the break: each slice's role is worked out, and you can change it), B.FX (REV TAPE OCT+ OCT- CUT RISE DIVE), KICK
  SNARE HAT CLAP. Every lane its own length (1-64 steps), every step its velocity, chance, pitch, ratchet; 16
  patterns, picked by MIDI notes 0-15 from the DAW. It follows the host's position to the sample.
- **Your sounds**: drop a break (WAV, AIFF, FLAC, OGG, MP3) anywhere, a sample on KICK, SNARE, HAT or CLAP; they are
  kept inside your project.
- **Live**: ROLL 1/8, 1/16, 1/32, KILL KICK, KILL BREAK, the break's DJ filter, the DUCK.
- **Clean at any speed**: breaks are read through a windowed sinc whose cutoff follows the speed (sped up or pitched
  up, nothing folds back); KEEP PITCH plays a 135 BPM break at 230 without going up; the output's ceiling is a
  look-ahead limiter (no clipping), its latency told to the DAW; KICK, DRUMS and BREAK on outputs of their own.

What comes next: [docs/ROADMAP.md](docs/ROADMAP.md).

![The window](docs/window.png)

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release        # JUCE 9.0.6 is fetched (or -DJUCE_DIR=...)
cmake --build build --target LoafBreakerX_VST3 LoafBreakerX_Standalone
build/lbx_render Resources/breaks out                  # the engine's checks
```

CHOPPAH (profikid) and the FM-1 firmware LOAF BREAKER are where this comes from. Barlow Condensed: SIL OFL.
