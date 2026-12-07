// LOAF BREAKER X: what a new instance starts with. The kicks as the FM-1's are heard (TERROR, SPINE, 909, GABBER, and
// FLEXOR 12: FLEXOR's live kick, everything moderate so DRIVE, DISTO, PRE EQ and SUB SPLIT stack in any order), and
// eight patterns to play over at once.
#pragma once
#include "Engine.h"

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

// a pattern from five strings of 32: BREAK ('.' its own slice, '-' hold, '_' rest, 'a'..'z' 'A'..'F' slices 1..32),
// then KICK SNARE HAT CLAP ('.' off, 'x' on, 'X' accent; the HAT 'o' open)
inline void patternFrom(Pattern& p, const char* b, const char* k, const char* sn, const char* h, const char* c) {
    p.clear();
    for (int i = 0; i < kSteps; ++i) {
        char x = b[i];
        uint8_t v = x == '-' ? (uint8_t)BK_HOLD : x == '_' ? (uint8_t)BK_REST : x >= 'a' && x <= 'z' ? (uint8_t)(BK_SLICE0 + x - 'a')
                  : x >= 'A' && x <= 'F' ? (uint8_t)(BK_SLICE0 + 26 + x - 'A') : (uint8_t)BK_LOOP;
        p.set(L_BREAK, i, v);
        auto d = [](char y) -> uint8_t { return y == 'x' ? 1 : y == 'X' ? 2 : y == 'o' ? 2 : 0; };
        p.set(L_KICK, i, d(k[i])); p.set(L_SNARE, i, d(sn[i])); p.set(L_CLAP, i, d(c[i]));
        p.set(L_HAT, i, h[i] == 'x' ? 1 : h[i] == 'o' ? 2 : h[i] == 'X' ? 3 : 0);
    }
}

inline const char* const* patternNames() {
    static const char* const N[kPatterns] = {"LOOP", "GABBER", "TERROR", "HALFTIME", "CHOP", "ROLLER", "BUILD", "EMPTY"};
    return N;
}

inline void defaultPatterns(Pattern* P) {
    const char* none = "................................";
    // 1 the break as it is, a kick on every beat
    patternFrom(P[0], "................................", "x...x...x...x...x...x...x...x...", none, none, none);
    // 2 gabber: four on the floor, the off-beat hat
    patternFrom(P[1], "................................", "X...x...x...x...X...x...x...x...", none,
                "..x...x...x...x...x...x...x...x.", "....x.......x.......x.......x...");
    // 3 terror: the kick doubled, the break chopped
    patternFrom(P[2], "....mm..abcd....efgh..ij....abcd", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", none, none,
                "....x.......x.......x.......x...");
    // 4 halftime: a kick on 1 and the 3rd beat's &, snare on 3
    patternFrom(P[3], "................................", "X.........x.....X.........x.....", "........X...............X.......",
                "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.", none);
    // 5 chop: the slices out of order, rests
    patternFrom(P[4], "aeccaecc_ige-kmaeccaeccigekm_omq", "x.....x...x.....x.....x...x.....", none, "..x...x...x...x...x...x...x...xo", none);
    // 6 roller: the break with a running hat
    patternFrom(P[5], "................................", "x..x..x...x..x..x..x..x...x..x..", "....X.......X.......X.......X...",
                "xxXxxxXxxxXxxxXxxxXxxxXxxxXxxxXo", none);
    // 7 build: the snare rolling up
    patternFrom(P[6], "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee", "x...x...x...x...x...x...x...xxxx", "x...x...x.x.x.x.xxxxxxxxXXXXXXXX", none, none);
    // 8 empty
    patternFrom(P[7], "________________________________", none, none, none, none);
}

}  // namespace lbx
