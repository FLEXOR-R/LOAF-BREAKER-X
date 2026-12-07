// LOAF BREAKER X: CHAOS, the break varied (the FM-1's HOME › CHAOS and CHAOS+, rethought). Each step of the break
// may take another slice of the same role (a snare for a snare), turn round, or roll; drawn from a hash of the seed,
// the step and the loop, never from a random number: the same variation every time the loop comes round (or a new one
// every EVOLVE loops), so a take can be played again and the window can draw what will happen.
#pragma once
#include <cstdint>
#include "Breaks.h"

namespace lbx {

enum ChaosTarget { CT_ALL, CT_NO_KICK, CT_SNARES, CT_HATS, CT_N };
enum ChaosWhere { CW_ALL, CW_BAR2, CW_LAST_BEAT, CW_LAST_BAR, CW_OFFBEATS, CW_N };
inline const char* chaosTargetName(int i) {
    static const char* N[CT_N] = {"ALL", "NO KICK", "SNARES", "HATS"};
    return N[i < 0 || i >= CT_N ? 0 : i];
}
inline const char* chaosWhereName(int i) {
    static const char* N[CW_N] = {"EVERYWHERE", "EVEN BARS", "LAST BEAT", "LAST BAR", "OFFBEATS"};
    return N[i < 0 || i >= CW_N ? 0 : i];
}
inline int chaosEvolveLoops(int e) { static const int L[5] = {0, 1, 2, 4, 8}; return L[e < 0 || e > 4 ? 0 : e]; }

struct ChaosParams {
    float amount = 0;    // 0..1: how many steps take another slice (0: CHAOS off)
    float rev = 0.3f;    // 0..1: of those, how many turn round (as a share of AMOUNT)
    float rolls = 0.3f;  // 0..1: rolls (snares x3, the others x2), as a share of AMOUNT
    int seed = 1;        // 0..99: another variation
    int evolve = 0;      // 0 OFF (the same every loop), 1 every loop, 2, 3, 4: every 1 2 4 8 loops another
    int target = CT_ALL; // which slices are touched
    int where = CW_ALL;  // which steps
};

// a step's change: the slice to play, reversed or not, its rolls (1: none); kind CH_* what changed
enum { CH_SWAP = 1, CH_REV = 2, CH_ROLL = 4 };
struct ChaosHit { int slice; bool rev; int rat; uint8_t kind; };

inline uint32_t chHash(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float chU(uint32_t h) { return (float)(h >> 8) * (1.0f / 16777216.0f); }   // 0..1

// step: the place in the break lane (0 .. len - 1); epoch: the loop's number (EVOLVE), 0 when it doesn't evolve
inline bool chaosWhereOk(int where, int step, int len) {
    int bar = step / 16, in = step % 16;
    switch (where) {
    case CW_BAR2: return (bar & 1) == 1;
    case CW_LAST_BEAT: return in >= 12;
    case CW_LAST_BAR: return bar == (len - 1) / 16;
    case CW_OFFBEATS: return (in & 1) == 1;
    default: return true;
    }
}

inline ChaosHit chaosAt(const ChaosParams& c, const uint8_t* roles, int ns, int slice, int step, int len, uint32_t epoch) {
    ChaosHit h{slice, false, 1, 0};
    if (c.amount <= 0.0f || slice < 0 || ns <= 1 || !chaosWhereOk(c.where, step, len)) return h;
    uint8_t r = roles[slice % ns];
    if ((c.target == CT_NO_KICK && (r & R_K)) || (c.target == CT_SNARES && !(r & R_S)) || (c.target == CT_HATS && !(r & R_H))) return h;
    uint32_t base = chHash((uint32_t)c.seed * 0x9e3779b9U ^ epoch * 0x85ebca6bU ^ (uint32_t)step * 0xc2b2ae35U);
    // another slice of the same role (S first, then K, then H; none: another without a role)
    if (chU(chHash(base ^ 1u)) < c.amount) {
        uint8_t want = (r & R_S) ? R_S : (r & R_K) ? R_K : (r & R_H) ? R_H : 0;
        int cnt = 0;
        for (int s = 0; s < ns; ++s)
            if (s != slice && (want ? (roles[s] & want) != 0 : roles[s] == 0)) ++cnt;
        if (cnt > 0) {
            int pick = (int)(chHash(base ^ 2u) % (uint32_t)cnt);
            for (int s = 0; s < ns; ++s)
                if (s != slice && (want ? (roles[s] & want) != 0 : roles[s] == 0) && pick-- == 0) { h.slice = s; break; }
            h.kind |= CH_SWAP;
        }
    }
    if (chU(chHash(base ^ 3u)) < c.amount * c.rev) { h.rev = true; h.kind |= CH_REV; }
    if (chU(chHash(base ^ 4u)) < c.amount * c.rolls) { h.rat = (roles[h.slice % ns] & R_S) ? 3 : 2; h.kind |= CH_ROLL; }
    return h;
}

inline uint32_t chaosEpoch(const ChaosParams& c, long loops) {
    int l = chaosEvolveLoops(c.evolve);
    if (!l) return 0u;
    return (uint32_t)(loops >= 0 ? loops / l : -((-loops + l - 1) / l));
}

} // namespace lbx
