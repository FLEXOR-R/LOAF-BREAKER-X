// LOAF BREAKER X: a pattern as notes, for a MIDI clip in the DAW. Read back in MIDI ONLY, the clip plays what the
// pattern plays: KICK 36, SNARE 38, HAT 42 (open 46), CLAP 39; the break's slices 48 up (slice n: 48 + n - 1), the
// B. lanes' hits resolved to the slice they pick, HOLD lengthening the slice before, REST ending it; a ratchet as its
// hits; the lanes' own lengths unrolled over the bars asked. What MIDI can't carry is left out: B.FX, a step's chance
// (every hit is written), a step's pitch and reversal.
#pragma once
#include "Engine.h"
#include <vector>

namespace lbx {

struct NoteOut {
    double start, len;   // in 16ths from the clip's start
    int note;
    float vel;           // 0..1
};

inline std::vector<NoteOut> patternNotes(const Pattern& P, const Break* b, int steps) {
    std::vector<NoteOut> out;
    static const int DL[4] = {L_KICK, L_SNARE, L_HAT, L_CLAP};
    static const int DN[4] = {36, 38, 42, 39};
    int ns = b ? b->slices() : 32, cyc[3] = {};
    long brkNote = -1;   // the break's note still sounding (its index in out)
    for (int ps = 0; ps < steps; ++ps) {
        for (int d = 0; d < 4; ++d) {
            const Step& s = P.at(DL[d], ps);
            if (!s.v) continue;
            int note = d == 2 && (s.flags & SF_OPEN) ? 46 : DN[d];
            for (int j = 0; j < s.rat; ++j)
                out.push_back({ps + (double)j / s.rat, 0.9 / s.rat, note, s.vel / 127.0f * (j ? 1.0f - 0.08f * (float)j / s.rat : 1.0f)});
        }
        // the break, as the engine resolves it
        int loopSlice = (int)((ps % P.len[L_BREAK]) % ns), sl = -1;
        const Step* src = nullptr;
        static const int RL[3] = {L_BS, L_BK, L_BH};
        static const uint8_t RB[3] = {R_S, R_K, R_H};
        for (int j = 0; j < 3 && sl < 0 && b; ++j) {
            const Step& s = P.at(RL[j], ps);
            if (!s.v) continue;
            int first = -1, last = -1, cnt = 0;
            for (int k = 0; k < ns; ++k) if (b->roles[(size_t)k] & RB[j]) { if (first < 0) first = k; last = k; ++cnt; }
            if (!cnt) continue;
            auto nth = [&](int want) { for (int k = 0; k < ns; ++k) if ((b->roles[(size_t)k] & RB[j]) && want-- == 0) return k; return first; };
            switch (P.pick) {
            case PK_FIRST: sl = first; break;
            case PK_CYCLE: sl = nth(cyc[RB[j] >> 1]++ % cnt); break;
            case PK_RANDOM: sl = nth((int)(((uint32_t)ps * 2654435761u ^ (uint32_t)RB[j] * 40503u) >> 8) % cnt); break;
            default:
                sl = last;
                for (int k = std::min(loopSlice, ns - 1); k >= 0; --k) if (b->roles[(size_t)k] & RB[j]) { sl = k; break; }
            }
            src = &s;
        }
        if (sl < 0) {
            const Step& s = P.at(L_BREAK, ps);
            src = &s;
            if (s.v == BK_REST) { brkNote = -1; continue; }
            if (s.v == BK_HOLD) { if (brkNote >= 0) out[(size_t)brkNote].len += 1.0; continue; }
            sl = s.v == BK_LOOP ? loopSlice : (int)(s.v - BK_SLICE0) % ns;
        }
        if (48 + sl > 127) continue;
        for (int j = 0; j < src->rat; ++j) {
            out.push_back({ps + (double)j / src->rat, 1.0 / src->rat, 48 + sl, std::min(1.0f, src->vel / 100.0f * 0.8f)});
            brkNote = (long)out.size() - 1;
        }
    }
    std::sort(out.begin(), out.end(), [](const NoteOut& a, const NoteOut& c) { return a.start < c.start; });
    return out;
}

}  // namespace lbx
