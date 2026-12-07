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
  anti-aliased on top of that: pushed to the maximum, what folds back stays 80-90 dB down. PRE EQ into the
  distortion, SUB SPLIT to keep the lows clean, the kicks as the FM-1's (FLEXOR 12, TERROR, SPINE, GABBER ...).
- **The break** is cut into 32 slices on an even grid and stays on the beat at any tempo; each step plays its own
  slice, another one, holds or rests. Click a slice to hear it; MIDI notes 48-79 play them too.
- **The pattern**: 32 steps, BREAK KICK SNARE HAT CLAP, eight patterns. In a DAW it follows the host's position to
  the sample.
- **Live**: ROLL 1/8, 1/16, 1/32, KILL KICK, KILL BREAK, the break's DJ filter, the DUCK.

![The window](docs/window.png)

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release        # JUCE 9.0.6 is fetched (or -DJUCE_DIR=...)
cmake --build build --target LoafBreakerX_VST3 LoafBreakerX_Standalone
build/lbx_render Resources/breaks out                  # the engine's checks
```

CHOPPAH (profikid) and the FM-1 firmware LOAF BREAKER are where this comes from. Barlow Condensed: SIL OFL.
