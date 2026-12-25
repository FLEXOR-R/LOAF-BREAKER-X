# LOAF BREAKER X (VST-X): notes for Claude sessions

VST-X (7 Dec 2026, FLEXOR: "on va parler de VST-X pour parler de cette VST indépendante"): what FLEXOR calls this
plugin. **Every firmware function that makes or changes sound comes here too** (FLEXOR, the same day: "dès que je
rajoute une fonction pertinente au firmware de la FM1, il soit reporté ... sur la VST-X ... une fonction ... qui rajoute
de l'audio, qui rajoute un effet sur le kick"): after the FM-1 and the FM-1's VST (the firmware's CLAUDE.md, FLEXOR-R/
loaf-breaker's dev, says the order), rethought here: no aliasing, a window with a picture of what it does wherever one
makes sense (FLEXOR: "chaque effet puisse avoir un visuel qui est attaché quand c'est pertinent"), its tests, a TEST.
The firmware's menus, screen and storage stay its own.

FLEXOR's plugin of its own (7 Dec 2026, FLEXOR: "une VST qui n'est pas en lien avec la machine FM1 ... fini les
soucis d'aliasing ... complètement indépendante ... un fonctionnement et un visuel un peu plus digeste", keeping
LOAF BREAKER's identity and sound). His choices: a new private repository, the engine rethought from scratch, a first
version "le cœur jouable" (kick, break slices, drums, sequencer, a simple window). Not the FM-1's VST
(FLEXOR-R/loaf-breaker-vst, the firmware run as a plugin): nothing of the firmware's code here.

The aim (7 Dec 2026, FLEXOR: "l'élément principal ... pour poser des tracks sur Ableton ou sur FL Studio ... très
complet par rapport à l'import de samples et un séquenceur ... qui regroupe les patterns de break et les patterns de
base ... garder toutes les fonctions de LOAF BREAKER, mais en plus complet ... un autre nom à un moment donné"): the
road in docs/ROADMAP.md. The repository: FLEXOR-R/LOAF-BREAKER-X (public and renamed 7 Dec 2026, FLEXOR; LOAF-LORD-S-DEN before), its page on LOAF BREAKER's site vstx/ (the firmware's app/site/vstx.html), compared with the FM-1's VST on vst/.

## Layout

- `Source/engine/` plain C++17, no JUCE, at the host's rate: Dsp.h (biquad, SVF, Down<R>: R x to 1x, a 32R - 1-tap
  Kaiser FIR), Kick.h (the voice at 8x; its shapes anti-aliased by their antiderivatives, `f` / `F`, ADAA1 in double, the
  phase in double; CRUSH's steps rounded (u - sin 2 pi u / 2 pi) so its F is exact; a new shape needs both f and F;
  a sample layer before the PRE EQ), Drums.h (SNARE HAT CLAP; the hat's squares PolyBLEP; a sample instead,
  Sample.h's OneShot), Breaks.h (1-8 bars of even slices, `roles` the Slice Map K S H by `analyse`: each slice's
  attack by band, lows under 130 Hz, the body round 700 Hz (1.8 kHz missed SATAN's snares), highs over 6.5 kHz; `guess`
  the bars and tempo; the voice playing fades out over 3 ms as the new one fades in over 1 (six voices: a start never
  takes one still sounding, `freeVoice`; a fade from the level the voice has, `fadeOut`; 16 Dec 2026, the firmware's
  rolls fix), positions in double, read through Resample.h's SincBank (cutoff
  following the speed), KEEP PITCH, PlayOpt pitch / reversed / BFX_*), Engine.h (the Pattern: 9 lanes
  L_BREAK L_BK L_BS L_BH L_BFX L_KICK L_SNARE L_HAT L_CLAP, each `len` 1-64, Step v vel chance pitch rat flags; the
  B. lanes win over BREAK, S then K then H, PICK; ratchets as timed events; PatternQueue: whole patterns from the UI,
  no lock; wantBreak / wantSample atomics; the drums and break delayed kKickLag 16 to meet the kick's FIR, then Dsp.h's
  Limiter (1.5 ms look-ahead, -0.3 dB on the true peak: InterPeak rebuilds 3 points between samples): latency() told to the host; stems: kick, drums, break, out of the main when on), Presets.h (kicks, `lane()` strings, 16 patterns), Wav.h.
- `Source/plugin/`: PluginProcessor (parameters in APVTS; outputs Kick, Drums, Break off by default; `model[16]` the UI's patterns, `commit` to the engine;
  breaks never freed while it runs, `slots` the audio thread's view; imports through AudioFormatManager; the state:
  the patterns binary base64, the imported breaks and samples as FLAC; MIDI 0-15 patterns, 36 38 42 46 39 drums, 48 up
  slices), PluginEditor (1280 x 830, scaled; StepEditor in a CallOutBox: right click a step; drag and drop).
- `tests/render.cpp` (the engine: patterns over breaks as a host drives them, the grid to the sample, a ratchet, a
  polymeter, B.SNARE, samples, the Slice Map of each break, aliasing of every shape), `tests/snap.cpp` (the plugin
  through processBlock, MIDI, imports from files, the state into a new instance, its window), `tests/shots.cpp` (lbx_shots OUTDIR BREAK.wav SNARE.wav: the pictures, docs/window.png).
- Breaks: Resources/breaks/bN.wav and index.txt (`n|NAME|BPM|BARS`), from the firmware's bank (AMEN10 135, UPDOWN
  165, AMEN19 172, FOCUZ 175, DETEST 175, AMEN14 175).

The floating windows and the KICK editor (7 Dec 2026, FLEXOR: "des boutons ... je clique dessus et ça m'ouvre une
petite fenêtre flottante avec le graphique ... à un clic près d'ouvrir des fenêtres intéressantes ... des visuels sur
les courbes ... une section kick plus détaillée ... c'est pas obligé d'être sur le même rangement que le firmware ... je
suis beaucoup moins limité, donc il faut repenser le truc"): Source/plugin/Panels.* `FloatPanel` (dragged by its
title, its cross closes it; Main::openPanel(id) toggles, `floats`, a Chip lit while open), `makePanel` ids kick preeq
kickeq disto sub cross duck filter snare hat clap master brkmix chaos sculpt fx build keys (MasterView: the short-term loudness and the limiter's
reduction over 30 s, sampled by its own timer; the levels). Curves drawn from the sound's own maths: EqCurve (BiquadT::magDb of
the same filters; a handle dragged freq / gain, the wheel Q, double click 0 dB), KickPreview (the kick rendered by a
Kick of the knobs' settings: wave, pitchAt, ampAt), ShaperCurve (Kick::transfer), SubCurve (LR4), GainCurve (CROSS's
envelope over the kick, DUCK's, the DJ filter's response), DrumPreview. KickEditor (1236 x 736): THE KICK, PITCH,
BODY AND CLICK, IN TIME (TimeCurve: the level, the drive's factor, the tail's mode from TAIL AT dragged; CLASSIC CLEAN
DIRTY CHOP as buttons; DRIVE ENV), HARMONICS (HarmBars dragged), SAMPLE LAYER, OUT (the way through drawn), PRE EQ,
DISTORTION (the six types as buttons), SUB SPLIT, KICK EQ. Kick.h: TailMode (CLEAN crossfades to the body's sine at
the level the distorted one had, `cleanScale`; DIRTY the drive 0.35x rising to 3x by TAIL AT; CHOP (1-x)^2 over 35 ms),
DRIVE ENV (1 + depth x 3 e^(-t/time)), harm[4] the body's 2nd-5th; all off: the code before, untouched (`shaped`,
`harmOn`). TERROR: a CLEAN tail (the FM-1's); GABBER a DRIVE ENV; DOOM DIRTY. No kick of FLEXOR's own among the presets (25 Dec 2026: "Il ne faut pas que mes
kicks soient dans les versions publiques ce sont mes kicks"): FLEXOR 12, the first preset and a new project's kick up to 0.1.3, is out in 0.1.4; a new project starts on
GABBER (`kickPresets()[0]`, where the parameters take their defaults). The main KICK panel: nine knobs, the kick small, LEVEL, PRE EQ DISTO SUB KICK EQ, EDIT KICK; MIX: DUCK CROSS
FILTER; a drum's name its window. lbx_snap opens each; lbx_shots draws each (08_panel_*).

BREAK MIX (the firmware's, 7 Dec 2026): Breaks.h a voice takes its slice's role at play (S, then K, then H), its level
`roleG` glided 25 ms from `setRoleGains`; PlayOpt.mixRoles narrows it (ON KICK: a kick step; ON 5+13: the snare on
the 5th / 13th 16ths); MixParams bm* in dB (-30 OFF), bmActive OFF KICK PLAYS KICK KILLED (WITH KICK, NO KICK until 15 Dec 2026, the firmware's 0.9.134) ALWAYS ON KICK ON 5+13 (ON 5+13
with the kicks, as the FM-1's). Window `brkmix` (BreakMixView: the break in its roles' colours at their levels, three
faders, ACTIVE as buttons), its chip beside KEEP PITCH. Panels.cpp's Box: `owned` before `layout` (attachments in a
layout go before their sliders; the other order crashed on close).

The black keys (7 Dec 2026, the FM-1's BKF_*, rethought): Engine.h `PadFn` (PF_R8 .. PF_BMX, `padShort` /
`padLong`, `pfBit`), `liveUi` | `liveMidi` the keys on as function bits, `updateLive` once a block: the rolls, KIL KBR
(with killKick / killBreak), REV RND (the step's slice reversed / another), GAT (each 16th's second half shut), DUB
(Dsp.h DubDelay, 3/16, crossed), BMX (BREAK MIX as ALWAYS), X2 X4 TRI (the kicks: odd steps, every step, 8th-note
triplets from the next beat), and the edges: HLF (the voice playing runs on at 0.5, the steps quiet: `breakHeld`, as the
firmware's 7 Dec fix), VNL (down to 0 over a beat, back in 80 ms), FRZ (the place taken, played again every half 16th).
A picture for each effect (7 Dec 2026, FLEXOR: "chaque effet puisse avoir un visuel ... quand c'est pertinent"): the
window `keys` (KeysView, SEE THEM under BLACK KEYS): the twelve keys as cards, `drawPadFn` each function's picture (the
rolls' ticks, REV / HLF / FRZ where the break reads, VNL's speed, GAT / CHOP / PUMP / KBR their gain, DUB's echoes, RND,
X2 / X4 / TRI's kicks, BMX's levels, CHS, BLD, SHR's fill, RISE / DIVE their filter now (Engine `arpSweep` / `arpAmt`)
and where it goes, RADIO BOOM LO-FI JET their response, PAN, CRUSH / DIST their curve, RING); lit while on, a click
plays, a right click Main::padMenu. The FILTER window draws DRUM FLT's curve too; the step editor draws a B.FX step
(where the slice reads over its 16th). A new effect: its picture where it makes sense.

The keys' settings (7 Dec 2026, the FM-1's held keys' knobs): MixParams rollStart (RS_GRID the step after, RS_NOW
from `pos` at the press, RS_8TH / RS_BEAT: armed, the break holding, until ps % 2 / % 4), kbrMode (KB_CUT: brk.stop at
the press and the steps silent, `kbCut`; KB_FADE: `kbG` down over a quarter bar, the break running on, back in 5 ms),
kilLink 1..4 / kilLinkMode (FxUnit::setGate: the slot faded over 10 ms, off while KIL holds or on only then, `kilNow`
whatever it mutes, as the firmware's kil_link_now), kilWhat (16 Dec 2026, the FM-1's KIL MUTES: KW_KICKS as before,
KW_DRUMS the snare hat clap, KW_ALL both; `kkNow` the kicks out (BREAK MIX's KICK PLAYS / KICK KILLED and ON KICK read
it), `kdNow` the drums' new hits dropped in drumHit, the sequencer's, MIDI's, the ratchets'). Parameters r_start
kbr_mode kil_link kil_lmode kil_what; the key's right-click menu shows those of its function.

The ARP's effects as keys (7 Dec 2026): PF_RISE .. PF_BOOM, Arp.h `ArpBank` on the break (render, before DUB): RISE a
highpass 20 Hz - 2 kHz over the bar held and back over a quarter bar let go (the FM-1's RETURN), DIVE a lowpass 20 kHz
- 200 Hz, RADIO two bandpasses at 1.2 kHz driven, JET a flanger, PAN on the 8ths, BOOM +9 dB at 110 Hz; then (7 Dec,
the rule) CRUSH (32 levels, a rounded staircase) and DIST (tanh 5x) at 4x between Dsp.h's `Up<R>` and Down<R>, ADAA1
(-70 / -72 dB on a 2 kHz sine; 2x was -66), LO-FI (140 Hz - 3.4 kHz, a 0.7 Hz wobble), RING (523 Hz), CHOP (32nds),
PUMP (the ARP's DUCK: down at each beat, back over it, from the engine's `pos`); 5 ms fades; none on: untouched. PF_*
is 32 now: the live masks' bits are full (static_assert), another function needs 64-bit masks. The processor: `padFn[12]` / `padLatch[12]` (the FM-1's FLEXOR LAYOUT: R8 R16 R32 DUB RISE TRI X4
X2 GAT CHS KIL KBR; TRI X4 X2 CHS KIL KBR latched), the
state's PADS child, `padSet` (the window), MIDI notes 16-27 (`padMidi`, the audio thread). X2 X4 TRI latched one on at a time (14 Dec 2026,
the firmware's x2_solo): `kickSolo` in padSet (padUi) and the FM-1's padPress (ctlPad), each set on its own thread. The window: the BLACK KEYS row,
a right click `padMenu` (by family, LATCH), `padLook`. lbx_render tests each function on a ramp break; lbx_snap the
latch, MIDI and the state.

SHRED (7 Dec 2026, the FM-1's HOME › SHRED, in the CHAOS window): MixParams shredMove (SH_*) shredEvery (bars, 0 by the
key) shredLen (shredSteps 4 8 16); Engine.h `shredZone` (the bar's last LENGTH steps, begun when EVERY's bar or
`shredArm`: PF_SHR's press), in onStep's break section: STUTTER / DRILL `fillRoll` 3 / 4 (rollHit 0.25 a step for 4,
rollRate the max of key, build, fill), TAPE STOP rampBoth to 0 over the fill (no new slice in it, back at its end:
`tapeOn`), REVERSE the fill's slices backwards and turned round, OCT UP +12, SNARE RUSH pickSlice R_S with x2 then x3.
Not during a BUILD. `shredNow` lights the SHR key. Parameters shr_move shr_every shr_len; the CHAOS window's bottom row
and its view's marks. CHAOS's MATH (each bar's first N 16ths) is left out: a lane's own length does it here.

BUILD and DROP (7 Dec 2026, the FM-1's SONG › DROP / BUILD as a key): MixParams buildBars buildStyle (BS_*) buildDrums
(BD_*) buildGap (buildGap16) buildAfter (0 SAME, 1 NEXT, 2.. P1..); Engine.h `bState` 0 / 1 armed (PF_BLD's press or
`buildAsk`; again: off) / 2 building from the next bar (ps % 16 == 0) / 3 the GAP, `buildStep` at each step's start
before the pattern is read: `buildRoll` 1/8 its first half, 1/16 the next quarter, 1/32 the rest (`rollRate` the key's
or the build's, wherever rollNow was read), RISE on the arp over the build (ArpBank::riseBars, `cut`), the drums left out
per DRUMS; the GAP silences every bus (gapG, 3 ms) and stops the break; the DROP sets the pattern, chooseKick, k0 = k.
Stopped: all off. `buildNow` / `buildDone` for the window. Parameters bld_bars bld_style bld_drums bld_gap bld_after;
the window `build` (BuildView: the parts, RISE, GAP, DROP, the playhead), its chip after CHAOS; the BLD key lit from
armed to the drop. lbx_render: armed at 18, the rolls on slice 0, the GAP silent, the DROP's pattern from its start.

The DUCK's SPARE (7 Dec 2026, the FM-1's D SPARE): MixParams.duckSpare (DS_OFF SNARE HAT BOTH); Breaks.h Voice.roles
(the slice's own, R_*), `rolesSounding`; the mix loop's duck gain b = duckG + (1 - duckG) x spareG, spareG following the
slice sounding (bp's) 5 ms each way. Parameter duck_spare, the DUCK window's SPARE selector. lbx_render: a kick on every
step, SNARE spared: the snares whole, the hats ducked. RAISED (16 Dec 2026, the FM-1's fifth, its rg_pr): DS_RAISED, each
role spared as far as BREAK MIX raises it, its dB / 12 (0 .. 1; `bmShare[3]`, worked out with the BREAK MIX gains, 0
while BREAK MIX isn't heard), the slice sounding's BREAK MIX role (`roleSounding`, Voice.role: 0 when ON KICK / ON 5+13
leave it out). lbx_render: snare +12 whole, hat +6 half spared, kick 0 dB as OFF, BREAK MIX OFF as OFF. duck_spare's
fifth choice: an older project keeps its index; a DAW's automation of it (normalised) shifts.

CROSS's ON (16 Dec 2026): MixParams.crossOn `XO_*` BREAK SNARE, SNARE LANE, BOTH SNARES, ANY HIT, BRK MIX SNARE (the
FM-1's BRK MIX: a break slice the step begins that BREAK MIX raises as a snare, `bmSnUp` BREAK MIX heard with its SNARE
above 0 dB and the voice's role 2 as BREAK MIX takes it, so ON KICK / ON 5+13 leave out the snares they leave out); the
FM-1's SN+GHOST has no twin (no PERC role here). Parameter x_on's fifth choice. lbx_render: crossed at +6, not at 0 dB,
nor BREAK MIX OFF, nor KICK KILLED with the kicks playing.

Each pattern its break (7 Dec 2026): Pattern.brkA (0 the selector's); Engine.h `patA[16]` / `patB[16]` (the processor,
each block, from the audio thread's patterns through `slots`), `chooseBreak` each block and as a pattern comes in (its
first step plays the new break); Breaks.h each Voice keeps the Break it began on (`b`, its speed `speedOf(b)`): another
break fades the old voice over 3 ms instead of cutting it. The processor's `breakFor(pattern)`, `uiPattern` (the edited
one), `breakShown`, `shownIndex` (BARS, BPM, the roles, the selector act on it); PATTERNS' "owna" by name. The window:
the BREAK lane's THIS PATTERN'S BREAK, its OWN badge, the selector's "(Pn)".

SPLIT (7 Dec 2026, the FM-1's A + B): Pattern.brkB (0 none, 1..128 a break's index + 1); Engine.h two players, `brk`
(A) and `brkB`, `bp` the one the steps play (rolls, FREEZE, HALF, the events, CROSS, pickSlice all through it; both
rendered, both given the speed, the role gains, the ramps: `rampBoth`, `stopBreak`); onStep switches to B on the
break lane's even bars ((ps % len) / 16 odd) when `wantBreakB` is set (the processor, each block, from the pattern
playing's brkB through `slots`), not while a roll or a held key holds; a HOLD over the switch plays B's own slice.
The state: PATTERNS' "splitb" (B by name, mapped once the breaks are read). The window: the BREAK lane's menu SPLIT:
BARS 2 AND 4 FROM, its A+B badge. lbx_render: a ramp A and a falling ramp B, bar by bar.

UNDO / REDO (7 Dec 2026): in Processor::commit (every pattern edit goes through it): a pattern that differs from its
`committed` copy (memcmp: Pattern is all bytes, no padding) pushes that copy on `undoStack` (one step for the same
pattern within 600 ms: a drag; 200 kept), REDO cleared; `undo` / `redo` swap with `redoStack` and commit; off while
the constructor and setStateInformation commit (`undoOn`, `undoReset`). The window: ↶ ↷ by the MIDI chip (dimmed when
empty), Main::keyPressed Ctrl / Cmd + Z, + Shift or Y; the grid takes the keyboard focus on a click.

Kick memories (7 Dec 2026, the FM-1's KICK 1-20 for a DAW's tracks): Engine.h `SpscQueue` (PatternQueue and KickQueue
are it), `kickMems` M1-M8 handed over whole, Pattern.kick (0 the knobs, 1..8 a memory), `chooseKick` each block and as
a pattern comes in (onStep's switch, start): `knobKick` from setKick or `kmem[]`; `kickPlaying` for the window. The
processor's `kmem` / `kmemSet`, `storeKickMem` / `recallKickMem`, `applyKick` (the presets go through it); the state:
KICKMEMS (each KickParams as bytes: KickParams only grows at its end, an older one reads into the front), PATTERNS'
"kicks". The window: the KICK editor's M1-M8 (MemChip: click recall, right click store, lit the one playing, a dot
filled), the KICK lane's menu (THIS PATTERN'S KICK, STORE THE KNOBS IN), its label's M badge.

The drums' lab (7 Dec 2026, the FM-1's SNARE / HAT / CLAP LABS and drum presets, rethought): Drums.h DrumParams snap
shape layer gate (0, 0.5, 0, 0: the drum as it was, each new term only when set; `shape == 0.5f` keeps the old maths):
SNAP a 2.5 kHz noise crack, SHAPE the snare's DROP / the hat's METAL (the six oscillators spread) / the clap's SPREAD
(its bursts' gap), LAYER a CLAP in the snare / NOISE on the hat / a falling BODY under the clap, GATE a cut at
drumGateMs. Presets.h `drumPresets(kind)` (a first set to be chosen by ear, as the firmware's were); parameters
X_snap X_shape X_layer X_gate (X: s h c), `applyDrumPreset`; the drum window: PRESET, the two knob rows.

FX (7 Dec 2026, the FM-1's FX slots for the DAW): Source/engine/Fx.h `FxUnit` (stereo at the host's rate, every line
in prepare; a new type starts clean: `reset`): REVERB an 8-line FDN (Householder, a one-pole DAMP each, SIZE the lines'
gains for -60 dB at reverbSecs, four allpasses diffusing, a pre-delay), DELAY ping-pong on the tempo (delay16: 1/16 ..
3/4), FILTER (Svf lowpass, MOVE a sine over two bars, worked out every 16 samples), PHASER (six allpasses), CHORUS (two
modulated lines), COMP (the sides' peak, 3 ms attack, half the reduction made up). REVERB DELAY CHORUS are sends (dry
whole), the others cross-fade by MIX; MIX 0 or EMPTY: untouched. Engine.h's mix: MixParams.fx[4] in order on their
FT_* target (bufL/R, bufDL/R, bufK + bufKR: the kick and its stem stereo from its first slot), FT_MIX on the sum before
the limiter. Parameters fxN_type fxN_tgt fxN_a fxN_b fxN_c fxN_mix; the window `fx` (FxPic per slot, Knob nameFn /
valueFn: the names and figures of the effect picked, `fxValueText`), its chip in MIX. lbx_render: the reverb's decay,
the delay's taps, the filter's cut, the comp's gain, every effect at its maximum bounded, MIX 0 untouched, the routing.

The kick's layers (7 Dec 2026, the FM-1's GRIT and SYNTH): KickParams grit gritMs gritHz (noise through a bandpass, its
own Rng, a 0.5 ms rise), synth synthMs synthTone synthShape synthOct (PolyBLEP saw / square on the kick's own pitch f
x 2^OCT, then a 24 dB lowpass at min(18 kHz, TONE): its endless harmonics would fold back in the distortion), both into
the body's sum before the SUB SPLIT and the PRE EQ; the voice ends when the body and both layers are quiet (`layEnv`);
off (0): the code before. In the SCULPT window's LAYERS row.

SCULPT (7 Dec 2026, the FM-1's SCREAM, WRECK, MB DRIVE, rethought for no aliasing): Kick.h after the distortion and
its TONE: `scream` (tanh up to 9x, ADAA, cross-faded in over its first third), `wreckRun` (WR_*: OCT y^2 then y^4, band
limited by construction, a 30 Hz highpass for the offset; RING y x sin of the kick's own phase x 2^(3 TONE); SUB a sine
at half the kick's phase; DIODE TAPE BIAS shapes with their integrals through `Adaa1`; then TONE's lowpass, MIX), then
the clean tail, the lows, `mbDrive` (LR4 at SPLIT and 5x it, each band the rest minus the one under: they sum back;
tanh ADAA each). `scrOn` / `wrOn` / `mbOn`: off, the code before (lbx_render checks sample for sample, and each
setting's change). |x| was tried for OCT: -66 dB, its corner too sharp. Parameters k_scream k_wreck k_wramt k_wrtone
k_wrmix k_mbl k_mbm k_mbh k_mbsplit; the window `sculpt` (SculptView: the first 80 ms with and without them, the bands,
SPLIT dragged), its chip by EDIT KICK and in the KICK editor's DISTORTION card.

CHAOS (7 Dec 2026, the FM-1's HOME › CHAOS / CHAOS+, rethought): Source/engine/Chaos.h `chaosAt` (a pure function: the
seed, the epoch, the step's place in the break lane hashed, `chHash`, never rng: another slice of the same role, S then
K then H, none: another without; REVERSE and ROLLS as shares of AMOUNT; rolls x3 a snare, x2 the others), TARGET
(CT_*), WHERE (CW_*), EVOLVE (`chaosEpoch`: the loops from the host's own position, k / the break lane's length, so the
same in every playback). Engine.h applies it in onStep after RANDOM (not on a HOLD), `chaosNow` (AMOUNT 0: the CHS key
plays it at 40 %; ALWAYS: CHS mutes it; ON THE KEY: CHS plays it), `chaosLoops` / `chaosHeard` for the window.
Parameters c_amt c_rev c_rolls c_seed c_evolve c_target c_where c_mode; the window `chaos` (ChaosView: the pattern
playing's break lane, each step's slice as chaosAt gives it, its role's colour, the old slice, ◀ reversed, dots the
rolls; the B. lanes' slice by FOLLOW / FIRST: `chaosPlan`, shared with PRINT), its chip after BREAK MIX. PRINT
(`chaosPrint`): the steps changed written into the playing pattern's break lane (slice, SF_REV, rat; the B. lanes at that
step cleared, a step left when one of them has another length), AMOUNT 0 after; UNDO the pattern and AMOUNT back. lbx_render: every step within its role and
as chaosAt says, SNARES, the CHS key both ways, the rolls, the loops alike, EVOLVE; lbx_snap PRINT step by step.

WAVETABLE (9 Dec 2026, the firmware's 0.9.129 DISTO wavetable, rethought): Source/engine/Wavetable.h `wtCurve(k, h)`
the 36 curves (WT_TABLES 4 x WT_CURVES 9, the firmware's names; steps, jumps and corners rounded: `sround`, `strunc`,
`swrap`, the triangle fold asin(0.97 sin)), `WtBank` (a singleton built in Kick::prepare, never on the audio thread,
~40 ms): F as a cubic Hermite through its nodes with f as the slope (saturating curves on s = h / (1 + |h|), 4096
nodes; periodic ones a period of 4, F = q x the period's integral + the rest), integrated by Gauss-Legendre. Kick.h:
KickParams wtTable (0 OFF: TYPE's shape, untouched) wtPos (0..8) wtScan (-4..4); f / F through `wf` / `wF` (h = x (1 + 3
disto) WT_IN 0.15, 0.85 x the two curves blended), `wtPlace` (POSITION + SCAN e^(-t / dropMs)), FPrev worked out again
each sample while the place moves. Parameters k_wtab k_wpos k_wscan; the window `wavetable` (WaveTableView: the table's
3 x 3, the two blended lit by their weights, a cell clicked the place; the curve at the drive, at the hit dimmed), the
DISTORTION window's WAVETABLE chip, the main DISTO selector's WT values. lbx_render: the 36 curves' aliasing on a
steady tail (a 3 s decay crossing a staircase's steps spreads its harmonics: the sound's own, not a fold back), F's
slope against f, SCAN, OFF sample for sample. MB DRIVE stays here (the firmware took it out on 9 Dec 2026; FLEXOR to
say).

The FM-1's VST refused what would make it sound unlike the machine (3 Dec 2026: no oversampling, other filters,
reverb, stretch, HQ mode); here all of that is welcome (7 Dec 2026, FLEXOR: "là, ça dépend plus de la FM1").

BREAK TIME and DRUM FLT (7 Dec 2026, the FM-1's, brought over by the rule above): MixParams breakTime (onStep's break
section returns on odd 16ths when set; `bps` the lane's step, ps / 2 for HALF, ps for HALF FAST; `blen16` / `bstepLen`
doubled; the players' speed at half the tempo; rollHit's lengths doubled in HALF only), drumFilter (render: the drums'
bus through `dflt` / `dfltR`, mapped as the break's DJ filter). DOUBLE (14 Dec 2026, the firmware's 0.9.131): breakTime 3, the
break at twice the tempo: onStep a second time at the 16th's middle (`dblAt` / `dblK` in the scheduler, `dblHalf` while
it runs: no drums, no build step), `bps` 2 ps + dblHalf, `blen16` / `bstepLen` halved, the players at twice the tempo,
rollHit's lengths halved; a start past the 16th's middle plays that half (`frac` >= 0.5). lbx_render's BREAK TIME DOUBLE. Parameters b_time, d_filter; TIME in the break's
toolbar, DRUM FLT in MIX (the FX chip moved to the toolbar).

The FM-1 as a controller (7 Dec 2026, FLEXOR: "piloter ... avec ma FM1 ... play pause ... un petit contrôleur MIDI
qui fonctionne avec la VST nativement"): the firmware's CONTROLLER (app.c's comment at `ctl_on`, main.c ctl_*): channel
16, short messages. VST-X (NEEDS_MIDI_OUTPUT, producesMidi): parameter `fm1`; Processor::fm1Block each block: CC 127 1
every second (the FM-1 enters, answers CC 127 1: `fm1Linked`, 3 s without a word: not there), CC 127 0 when turned off;
the LEDs as notes 0-14 / 16-42, velocity 1 glow 2 mid 3 lit, sent on change only (`ledB` / `ledK`, all again when it
comes back). onMidi hands channel 16 to `fm1In` while on: buttons (plat.h's B_* order: PLAY internalPlay, OCT- / OCT+
the pattern, SEL + a white key a pattern, REC the 12th black key, ENV buildAsk, SEQ shredAsk), keys by place F3..G5
(`whiteOf`: slices through heldSlice; `blackOf`: the black keys with their LATCH, `ctlPad` with padMidi into liveMidi),
encoders CC 16-22 and MASTER CC 25 / 24 counted (`fm1Enc`, `fm1Master`) and applied by `fm1Apply` (the timer: SELECT
tempo, ALGO break, PRESETS kick preset, K1 b_filter, K2 duck, K3 k_drive, K4 k_disto, MASTER master). The header's FM-1
button (FM-1 ... / FM-1 ON). lbx_snap plays a stand-in FM-1. A change to the firmware's protocol: here too.

The DAW (7 Dec 2026, FLEXOR: "toutes les choses qu'on a rajoutées pour que la VST communique avec un DAW ... le mute
MIDI ... exporter les patterns, lire le MIDI d'une certaine façon"; the FM-1's VST's of 3 Dec 2026): processBlock cut
at each MIDI event (`onMidi` on its own sample); the host's tempo followed stopped (Transport.hostTempo); the parameter
`daw` OFF / CLIP GATE (the FM-1 VST's DAW mode: heard from a note on, shut at the bar line once a whole bar passed
without one, `dawLastPpq`, 5 ms ramps on main and stems; stopped heard) / MIDI ONLY (Engine.seqMute, slices as a
sampler `playSlice`: on until the next); Export.h `patternNotes` (the engine's own resolution: B. lanes and PICK, HOLD
lengthening, REST ending, ratchets; not B.FX, chance, pitch, reversal) and `exportMidi` (96 tpq, the tempo, a temp
.mid) dragged out by the MidiChip (performExternalDragDropOfFiles); presets .lbxpreset (the state) in Documents / LOAF
BREAKER X / Presets; Loudness.h (BS.1770: K-weighting, M S, I gated by a 0.1 LU histogram, true peak 4x) on the main
output, reset at each host start or a click. lbx_snap checks each: a note on its sample, the tempo stopped, CLIP GATE,
GABBER's clip in MIDI ONLY against the sequencer (correlation 0.98), a preset. The FM-1 VST's macros: not needed,
every knob here is a parameter.

## Rules

- Nothing allocates or locks in the audio thread (processBlock reads cached parameter pointers; patterns, breaks and
  samples are handed over whole, never changed in place but a slice's role byte).
- Every shape's aliasing measured by lbx_render stays under -70 dB; keep it so. The measure: a pitch that doesn't
  divide the oversampled rate (297.3 Hz: at 300 the folded harmonics land on harmonics and nothing shows, as the
  first tests did), 100 Hz - 16 kHz (above, the decimation filter's band; below, the DC blocker). 8x was tried at first: no better than 4x for a sine. Since 7 Dec 2026 the kick
  runs at 8x (Kick::OS): SCREAM, SYNTH (a saw into the distortion), CLIP were -76, -66, -84 dB at 4x, all -79 to -91 at
  8x; the engine with everything on ~15 % of a core.
- CI: main is a TEST (draft pre-release lbx-test), release a release (VERSION; `git push origin main:release`, only
  when FLEXOR says so). docs/CHANGELOG.md, in English (8 Dec 2026, FLEXOR: "il faut que les VST soient en anglais": every word a player sees, the zip's README.txt too), is the release's notes: a section a version, written before it goes
  (0.1.0 the first, 7 Dec 2026); bump VERSION after a release. The workflow ignores pushes of .md files alone and a new
  `release` equal to main counts as one: then `gh workflow run build.yml --ref release` (0.1.0 went out so). Give FLEXOR
  the download link.
