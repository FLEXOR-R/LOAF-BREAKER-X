# LOAF BREAKER X (VST-X) : changelog

## 0.1.1 (à venir)

## 0.1.0 (7 décembre 2026), la première version

La VST indépendante : les kicks, les breaks et les drums de LOAF BREAKER, sans FM-1 derrière, pour faire des morceaux
dans Ableton et FL Studio. Son propre moteur, sans aliasing.

### Le son
- **Le kick à 8x** (suréchantillonné, anti-aliasé par ADAA en double) : chaque étage entre -79 et -91 dB d'aliasing à
  fond, même une saw dans la distorsion. Environ 15 % d'un cœur avec absolument tout allumé.
- **L'éditeur KICK** : tout le kick dans une fenêtre, rangé par ce que chaque réglage fait (pitch, corps et click, la
  queue dans le temps CLASSIC CLEAN DIRTY CHOP, DRIVE ENV, harmoniques, couche sample, PRE EQ, distorsion et ses six
  types, SUB SPLIT, KICK EQ).
- **SCULPT** : les couches GRIT (du bruit dans le corps) et SYNTH (une saw ou un carré sur le pitch du kick), SCREAM,
  WRECK (OCT RING SUB DIODE TAPE BIAS), MB DRIVE en trois bandes. Éteints, le kick est identique à l'échantillon près.
- **Mémoires de kick M1-M8**, et chaque pattern joue la sienne.
- **Le lab des drums** : SNAP, DROP / METAL / SPREAD, une CLAP dans la snare, du NOISE sur le hat, un BODY sous le clap,
  GATE ; des presets par drum (909, DNB TIGHT, ROLLER, FAT, AMEN SNAP, CROSS, GABBER…), à choisir à l'oreille.
- **FX** : quatre emplacements (REVERB, DELAY calé sur le tempo en ping-pong, FILTER avec MOVE, PHASER, CHORUS, COMP),
  chacun sur le BREAK, les DRUMS, le KICK ou tout le MIX.
- **BREAK MIX**, **CROSS**, **DUCK** avec SPARE (les snares et/ou les hats du break épargnés), **BREAK TIME** (NORMAL,
  HALF, HALF FAST), le filtre DJ du break et **DRUM FLT**, un limiteur à anticipation sur le true peak.

### Le break et le séquenceur
- Un seul séquenceur pour le break et les drums : BREAK, B.KICK B.SNARE B.HAT (la Slice Map), B.FX, KICK SNARE HAT CLAP ;
  chaque ligne de 1 à 64 pas, chaque pas sa vélocité, sa chance, son pitch, son ratchet ; 16 patterns.
- **Chaque pattern son break** (changé pile sur son premier pas), **SPLIT** (ses mesures 2 et 4 dans un autre break).
- **CHAOS** : le break varié par rôle, la même variation à chaque boucle (ou une nouvelle avec EVOLVE), PRINT dans le
  pattern. **SHRED** : une relance en fin de mesure (STUTTER, DRILL, REVERSE, TAPE STOP, OCT UP, SNARE RUSH).
- **BUILD et DROP** : les rolls de plus en plus rapides et/ou RISE, un GAP, le DROP sur n'importe quel pattern.
- **UNDO / REDO** de toutes les modifs de patterns (Ctrl/Cmd+Z).
- Les imports : breaks et samples glissés n'importe où, gardés dans le projet du DAW.

### Le live
- **Douze touches noires**, rangées comme ton FLEXOR LAYOUT, chacune une fonction du FM-1 : les rolls (et quand ils
  partent), REV HLF FRZ GAT VNL DUB RND KBR (CUT ou FADE) BMX CHS, KIL (relié à un slot FX), X2 X4 TRI, BLD, SHR, et les
  effets de l'ARP : RISE DIVE RADIO JET PAN BOOM CRUSH LO-FI DIST RING CHOP PUMP. Tenues ou verrouillées, notes MIDI
  16 à 27.
- **La FM-1 comme contrôleur** : VST-X parle le mode CONTROLLER du firmware. PLAY, les touches, les encodeurs, MASTER
  pilotent VST-X, ses LEDs suivent.

### Dans le DAW
- Le MIDI à l'échantillon près, le tempo de l'hôte suivi même à l'arrêt, DAW MODE (CLIP GATE, MIDI ONLY), le pattern
  glissé en clip MIDI, les presets en fichiers, le loudness (LUFS, true peak), des sorties séparées KICK, DRUMS, BREAK,
  la latence annoncée.

### Les fenêtres
- Un visuel pour chaque effet : PRE EQ et KICK EQ (les points se prennent à la souris), la distorsion, le SUB, CROSS,
  DUCK, les filtres, BREAK MIX, MASTER, CHAOS, SHRED, BUILD, FX, SCULPT, chaque drum, et la fenêtre KEYS : les douze
  touches dessinées en direct.
