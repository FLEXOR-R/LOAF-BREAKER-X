// LOAF BREAKER X: what a new instance starts with. The kicks as the FM-1's are heard (TERROR, SPINE, 909, GABBER, and
// FLEXOR 12: FLEXOR's live kick, everything moderate so DRIVE, DISTO, PRE EQ and SUB SPLIT stack in any order), and
// eight patterns to play over at once.
#pragma once
#include "Engine.h"
#include <cstdio>

namespace lbx {

struct KickPreset { const char* name; KickParams p; };

// the drums' presets (a first set by the FM-1's styles: 909, drum & bass, crossbreed, gabber; to be tuned by ear)
struct DrumPreset { const char* name; float level, tune, decay, tone, snap, shape, layer, gate; };
inline const DrumPreset* drumPresets(int kind, int& n) {
    static const DrumPreset SN[] = {{"909", 0.7f, 0, 0.5f, 0.5f, 0, 0.5f, 0, 0},
                                    {"DNB TIGHT", 0.72f, 3, 0.25f, 0.65f, 0.6f, 0.7f, 0, 0.22f},
                                    {"ROLLER", 0.7f, 1, 0.35f, 0.55f, 0.4f, 0.6f, 0.15f, 0},
                                    {"FAT", 0.75f, -3, 0.7f, 0.4f, 0.2f, 0.3f, 0.3f, 0},
                                    {"AMEN SNAP", 0.7f, 2, 0.3f, 0.7f, 0.75f, 0.8f, 0, 0.3f},
                                    {"CROSS", 0.72f, 2, 0.3f, 0.75f, 0.8f, 0.6f, 0.5f, 0.2f},
                                    {"GABBER", 0.75f, -2, 0.5f, 0.8f, 0.5f, 0.4f, 0.6f, 0}};
    static const DrumPreset HH[] = {{"909", 0.7f, 0, 0.5f, 0.5f, 0, 0.5f, 0, 0},
                                    {"TIGHT", 0.68f, 1, 0.2f, 0.7f, 0.3f, 0.5f, 0, 0.1f},
                                    {"METAL", 0.65f, 0, 0.45f, 0.4f, 0, 0.85f, 0, 0},
                                    {"DNB", 0.7f, 2, 0.35f, 0.6f, 0.2f, 0.6f, 0.3f, 0},
                                    {"HISS", 0.62f, 0, 0.5f, 0.8f, 0, 0.3f, 0.8f, 0}};
    static const DrumPreset CP[] = {{"909", 0.7f, 0, 0.5f, 0.5f, 0, 0.5f, 0, 0},
                                    {"TIGHT", 0.72f, 1, 0.2f, 0.6f, 0.3f, 0.35f, 0, 0.2f},
                                    {"BIG", 0.75f, -1, 0.8f, 0.45f, 0, 0.7f, 0.4f, 0},
                                    {"CROSS", 0.72f, 2, 0.4f, 0.7f, 0.5f, 0.5f, 0.2f, 0}};
    switch (kind) {
    case 0: n = (int)(sizeof SN / sizeof SN[0]); return SN;
    case 1: n = (int)(sizeof HH / sizeof HH[0]); return HH;
    default: n = (int)(sizeof CP / sizeof CP[0]); return CP;
    }
}

inline const KickPreset* kickPresets(int& n) {
    // each set field by field (KickParams grows: never by position)
    auto K = [](float tune, float drop, float dropMs, float decay, float click, float punch, float drive, float disto, int type,
                float tone, float xfreq, float eqL, float eqM, float eqH, float midHz, float level) {
        KickParams p;
        p.tune = tune; p.drop = drop; p.dropMs = dropMs; p.decayMs = decay; p.click = click; p.punch = punch;
        p.drive = drive; p.disto = disto; p.type = type; p.tone = tone; p.xfreq = xfreq;
        p.eqLow = eqL; p.eqMid = eqM; p.eqHigh = eqH; p.eqMidHz = midHz; p.level = level;
        return p;
    };
    static KickPreset P[8];
    static bool made = false;
    if (!made) {
        made = true;
        // FLEXOR 12 (his notes): a wide low boost and a narrow resonant mid into a moderate drive; the KICK EQ lifting
        // low, mid (1.7 kHz) and high a few dB
        KickParams f12 = K(42, 20, 170, 1300, 0.25f, 0.45f, 0.25f, 0.16f, DT_RECT, 0.55f, 40, 6, 5, 2, 340, 0.8f);
        f12.eqLowQ = 0.2f; f12.eqMidQ = 8.0f; f12.postLow = 3; f12.postMid = 2; f12.postMidHz = 1700; f12.postHigh = 2;
        f12.tailMode = TM_CLEAN; f12.tailAtMs = 250;   // his long CLEAN tail
        P[0] = {"FLEXOR 12", f12};
        KickParams ter = K(44, 30, 90, 1100, 0.35f, 0.5f, 0.55f, 0.45f, DT_RECT, 0.6f, 45, 4, 3, 0, 380, 0.8f);
        ter.tailMode = TM_CLEAN; ter.tailAtMs = 300;   // (the FM-1's TERROR: TAIL MODE CLEAN)
        P[1] = {"TERROR", ter};
        P[2] = {"SPINE", K(46, 34, 70, 900, 0.4f, 0.55f, 0.6f, 0.5f, DT_RECT, 0.5f, 0, 3, 2, 0, 400, 0.8f)};
        KickParams gab = K(50, 36, 55, 600, 0.45f, 0.6f, 0.7f, 0.6f, DT_TANH, 0.65f, 0, 2, 4, 1, 500, 0.78f);
        gab.denvDepth = 0.4f; gab.denvMs = 60;   // the hit harder
        P[3] = {"GABBER", gab};
        P[4] = {"909", K(50, 24, 40, 450, 0.5f, 0.5f, 0.05f, 0.05f, DT_TANH, 0.8f, 0, 0, 0, 0, 400, 0.85f)};
        P[5] = {"ROTTERDAM", K(48, 40, 50, 800, 0.35f, 0.65f, 0.8f, 0.7f, DT_CLIP, 0.55f, 0, 3, 3, 0, 450, 0.75f)};
        P[6] = {"FOLD", K(44, 30, 80, 1000, 0.3f, 0.5f, 0.5f, 0.55f, DT_FOLD, 0.5f, 45, 2, 4, 0, 360, 0.78f)};
        KickParams doom = K(38, 18, 200, 2200, 0.15f, 0.35f, 0.4f, 0.3f, DT_TUBE, 0.4f, 40, 5, 2, -2, 300, 0.82f);
        doom.tailMode = TM_DIRTY; doom.tailAtMs = 900; doom.harm[0] = 0.25f;   // a tail that grows dirtier
        P[7] = {"DOOM", doom};
    }
    n = 8;
    return P;
}

// a lane from a string, its length the string's:
//   BREAK  '.' its own slice, '-' hold, '_' rest, 'a'..'z' 'A'..'Z' slices 1..52
//   B.FX   '.' none, 'R' REV, 'T' TAPE, '+' OCT+, '-' OCT-, 'C' CUT, '^' RISE, 'v' DIVE
//   others '.' off, 'x' on, 'X' accent, 'o' the HAT open, '2' '3' '4' '6' '8' a ratchet, 'r' reversed
inline void lane(Pattern& p, int l, const char* str) {
    int n = 0;
    for (; str[n] && n < kMaxSteps; ++n) {
        char c = str[n];
        Step& s = p.s[l][n];
        s = Step();
        if (l == L_BREAK) {
            s.v = c == '-' ? BK_HOLD : c == '_' ? BK_REST : c >= 'a' && c <= 'z' ? (uint8_t)(BK_SLICE0 + c - 'a')
                : c >= 'A' && c <= 'Z' ? (uint8_t)(BK_SLICE0 + 26 + c - 'A') : BK_LOOP;
        } else if (l == L_BFX) {
            const char* F = ".RT+-C^v";
            for (int f = 1; f < BFX_N; ++f) if (F[f] == c) s.v = (uint8_t)f;
        } else if (c != '.') {
            s.v = 1;
            if (c == 'X') s.vel = 127;
            if (c == 'o') s.flags |= SF_OPEN;
            if (c == 'r') s.flags |= SF_REV;
            if (c >= '2' && c <= '8') { s.rat = (uint8_t)(c - '0'); s.vel = 90; }
        }
    }
    p.len[l] = (uint8_t)std::max(1, n);
}

struct PatSpec { const char* name; const char *brk, *bk, *bs, *bh, *bfx, *kick, *snare, *hat, *clap; };

inline void defaultPatterns(Pattern* P) {
    const char* e = "................................";   // 32 steps of nothing
    const char* loop = "................................";
    const char* hold = "--------------------------------";
    static const PatSpec S[kPatterns] = {
        {"LOOP", loop, e, e, e, e, "x...x...x...x...x...x...x...x...", e, e, e},
        {"GABBER", loop, e, e, e, e, "X...x...x...x...X...x...x...x...", e, "..x...x...x...x...x...x...x...x.", "....x.......x.......x.......x..."},
        {"TERROR", "....mm..abcd....efgh..ij....abcd", e, e, e, e, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", e, e, "....x.......x.......x.......x..."},
        {"HALFTIME", loop, e, e, e, e, "X.........x.....X.........x.....", "........X...............X.......", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", e},
        {"CHOP", "aeccaecc_ige-kmaeccaeccigekm_omq", e, e, e, e, "x.....x...x.....x.....x...x.....", e, "..x...x...x...x...x...x...x...xo", e},
        {"ROLLER", loop, e, e, e, e, "x..x..x...x..x..x..x..x...x..x..", "....X.......X.......X.......X...", "xxXxxxXxxxXxxxXxxxXxxxXxxxXxxxXo", e},
        {"BUILD", "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee", e, e, e, "................^^^^^^^^^^^^^^^^", "x...x...x...x...x...x...x...4444", "x...x...x.x.x.x.xxxx2222444488XX", e, e},
        {"AMEN SEQ", hold, "x.....x...x.....x.x.......x.....", "....x.......x.......x..2....x...", "..x...x.x...x.x...x...x.x...x.x.", e, "x...x...x...x...x...x...x...x...", e, e, e},
        {"JUNGLE", hold, "x.........x.......x.......x.....", "....x..2....x.x.....x..2....x..x", "x.x.x.xxx.x.x.x.x.x.x.xxx.x.x.x.", e, "x.........x.......x.........x...", e, e, e},
        {"BREAKCORE", "a.cd.fghaacdefgh.jklmnopqqqqQRST", e, "............x...........4.....8.", e, "...R....T.......C.C.....+..-...v", "x.x.xx.xx.x.x.xxx.x.xx.xx.x.x.x4", e, e, "....x.......x.......x.......x..."},
        {"STUTTER", "a2..e...a...m.4.a...e...a6..m8..", e, e, e, e, "x...x...x...x...x...x...x...x...", e, e, e},
        {"POLY", loop, e, "....x", "x.x", e, "x..x..x.", e, "..x.", "......x"},
        {"EMPTY 1", loop, e, e, e, e, e, e, e, e},
        {"EMPTY 2", loop, e, e, e, e, e, e, e, e},
        {"EMPTY 3", loop, e, e, e, e, e, e, e, e},
        {"EMPTY 4", loop, e, e, e, e, e, e, e, e},
    };
    for (int i = 0; i < kPatterns; ++i) {
        Pattern& p = P[i];
        p.clear();
        std::snprintf(p.name, sizeof p.name, "%s", S[i].name);
        const char* L[L_N] = {S[i].brk, S[i].bk, S[i].bs, S[i].bh, S[i].bfx, S[i].kick, S[i].snare, S[i].hat, S[i].clap};
        for (int l = 0; l < L_N; ++l) lane(p, l, L[l]);
    }
    // STUTTER: its digits are ratchets on BREAK's slices (the BREAK lane reads only letters)
    {
        Pattern& p = P[10];
        const char* st = S[10].brk;
        for (int k = 0; k < 32; ++k) if (st[k] >= '2' && st[k] <= '8') { p.s[L_BREAK][k].v = BK_SLICE0; p.s[L_BREAK][k].rat = (uint8_t)(st[k] - '0'); }
    }
}

}  // namespace lbx
