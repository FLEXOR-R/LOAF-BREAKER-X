// LOAF BREAKER X: what a new instance starts with. The kicks as the FM-1's are heard (TERROR, SPINE, 909, GABBER, and
// FLEXOR 12: FLEXOR's live kick, everything moderate so DRIVE, DISTO, PRE EQ and SUB SPLIT stack in any order), and
// eight patterns to play over at once.
#pragma once
#include "Engine.h"
#include <cstdio>

namespace lbx {

struct KickPreset { const char* name; KickParams p; };

inline const KickPreset* kickPresets(int& n) {
    static const KickPreset K[] = {
        // name        tune  drop dropMs decay click punch drive disto type     tone  xfreq eqL  eqM  eqH  midHz level
        {"FLEXOR 12", {42.0f, 20.0f, 170.0f, 1300.0f, 0.25f, 0.45f, 0.25f, 0.16f, DT_RECT, 0.55f, 40.0f, 6.0f, 5.0f, 2.0f, 340.0f, 0.8f}},
        {"TERROR",    {44.0f, 30.0f, 90.0f, 1100.0f, 0.35f, 0.5f, 0.55f, 0.45f, DT_RECT, 0.6f, 45.0f, 4.0f, 3.0f, 0.0f, 380.0f, 0.8f}},
        {"SPINE",     {46.0f, 34.0f, 70.0f, 900.0f, 0.4f, 0.55f, 0.6f, 0.5f, DT_RECT, 0.5f, 0.0f, 3.0f, 2.0f, 0.0f, 400.0f, 0.8f}},
        {"GABBER",    {50.0f, 36.0f, 55.0f, 600.0f, 0.45f, 0.6f, 0.7f, 0.6f, DT_TANH, 0.65f, 0.0f, 2.0f, 4.0f, 1.0f, 500.0f, 0.78f}},
        {"909",       {50.0f, 24.0f, 40.0f, 450.0f, 0.5f, 0.5f, 0.05f, 0.05f, DT_TANH, 0.8f, 0.0f, 0.0f, 0.0f, 0.0f, 400.0f, 0.85f}},
        {"ROTTERDAM", {48.0f, 40.0f, 50.0f, 800.0f, 0.35f, 0.65f, 0.8f, 0.7f, DT_CLIP, 0.55f, 0.0f, 3.0f, 3.0f, 0.0f, 450.0f, 0.75f}},
        {"FOLD",      {44.0f, 30.0f, 80.0f, 1000.0f, 0.3f, 0.5f, 0.5f, 0.55f, DT_FOLD, 0.5f, 45.0f, 2.0f, 4.0f, 0.0f, 360.0f, 0.78f}},
        {"DOOM",      {38.0f, 18.0f, 200.0f, 2200.0f, 0.15f, 0.35f, 0.4f, 0.3f, DT_TUBE, 0.4f, 40.0f, 5.0f, 2.0f, -2.0f, 300.0f, 0.82f}},
    };
    n = (int)(sizeof K / sizeof K[0]);
    return K;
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
