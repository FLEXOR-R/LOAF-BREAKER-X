// LOAF BREAKER X: the engine. One pattern holds the break and the drums together, nine lanes of up to 64 steps, each
// lane its own length (polymeter):
//   BREAK    the slice a step plays: the loop's own (LOOP), another one, HOLD (what plays rings on), REST
//   B.KICK   a kick of the break, B.SNARE a snare of it, B.HAT a hat of it (the Slice Map's roles, PICK which one);
//            on a step they win over BREAK, the snare first, then the kick, then the hat (as the FM-1's BRK SEQ)
//   B.FX     what the break's step does: REV TAPE OCT+ OCT- CUT RISE DIVE
//   KICK SNARE HAT CLAP   the synthesized (or imported) drums
// Every step: its velocity, its chance, its pitch, a ratchet (x2 .. x8 within the 16th), reversed (the HAT: open).
// The clock follows the host's position to the sample (ppq), or runs on its own tempo. Live: a slice played by hand,
// the rolls, KILL KICK, KILL BREAK, the break's DJ filter, the DUCK. The patterns come from the UI through a queue
// (whole patterns, copied between blocks): the audio thread never waits for anything.
#pragma once
#include "Breaks.h"
#include "Chaos.h"
#include "Fx.h"
#include "Arp.h"
#include "Drums.h"
#include "Kick.h"
#include <array>
#include <atomic>

namespace lbx {

constexpr int kMaxSteps = 64;
constexpr int kPatterns = 16;
constexpr int L_BREAK = 0, L_BK = 1, L_BS = 2, L_BH = 3, L_BFX = 4, L_KICK = 5, L_SNARE = 6, L_HAT = 7, L_CLAP = 8, L_N = 9;
inline bool breakLane(int l) { return l <= L_BFX; }

// the BREAK lane
constexpr uint8_t BK_LOOP = 0;     // the loop's own slice at that step (the break as recorded)
constexpr uint8_t BK_SLICE0 = 1;   // 1..128: slice n - 1
constexpr uint8_t BK_HOLD = 250;   // nothing new: what plays rings on
constexpr uint8_t BK_REST = 251;   // silence
// a step's flags
constexpr uint8_t SF_REV = 1;      // the slice reversed
constexpr uint8_t SF_OPEN = 2;     // the hat open
// which slice of a role a B. lane plays
enum Pick : uint8_t { PK_FOLLOW, PK_FIRST, PK_CYCLE, PK_RANDOM, PK_N };
inline const char* pickName(int i) { static const char* N[PK_N] = {"FOLLOW", "FIRST", "CYCLE", "RANDOM"}; return N[i % PK_N]; }
constexpr uint8_t kRatchets[] = {1, 2, 3, 4, 6, 8};

struct Step {
    uint8_t v = 0;         // on (1) / off (0); BREAK: BK_*; B.FX: BreakFx
    uint8_t vel = 100;     // 1..127
    uint8_t chance = 100;  // %
    int8_t pitch = 0;      // semitones
    uint8_t rat = 1;       // hits within the 16th
    uint8_t flags = 0;     // SF_*
};

struct Pattern {
    char name[16] = {};
    uint8_t len[L_N];
    uint8_t pick = PK_FOLLOW;
    uint8_t kick = 0;   // 0 the KICK knobs, 1..8 the kick memory M1-M8
    uint8_t brkB = 0;   // SPLIT: 0 none, 1..128 the break (its index + 1) whose even bars the break lane plays
    Step s[L_N][kMaxSteps];
    Pattern() { clear(); }
    void clear() {
        for (int l = 0; l < L_N; ++l) { len[l] = 32; for (Step& x : s[l]) x = Step(); }
        pick = PK_FOLLOW;
        kick = 0;
        brkB = 0;
    }
    int master() const { int m = 1; for (int l = 0; l < L_N; ++l) m = std::max(m, (int)len[l]); return m; }
    const Step& at(int l, long ps) const { return s[l][(size_t)(ps % len[l])]; }
};

// whole patterns from the UI to the audio thread: one writer, one reader, no lock
template <class T, int N>
class SpscQueue {
public:
    bool push(int idx, const T& p) {
        int h = head.load(std::memory_order_relaxed), n = (h + 1) % N;
        if (n == tail.load(std::memory_order_acquire)) return false;
        q[h].idx = idx; q[h].p = p;
        head.store(n, std::memory_order_release);
        return true;
    }
    template <class F> void drain(F&& f) {
        int t = tail.load(std::memory_order_relaxed);
        while (t != head.load(std::memory_order_acquire)) {
            f(q[t].idx, q[t].p);
            t = (t + 1) % N;
            tail.store(t, std::memory_order_release);
        }
    }
private:
    struct E { int idx = 0; T p; };
    E q[N];
    std::atomic<int> head{0}, tail{0};
};
using PatternQueue = SpscQueue<Pattern, 40>;
// the kick memories: M1-M8, each a whole kick, handed over the same way (a pattern may play one instead of the knobs)
constexpr int kKickMems = 8;
using KickQueue = SpscQueue<KickParams, 24>;

struct Transport {
    bool hostPlaying = false;   // the host says it plays and gives a position
    bool hostTempo = false;     // the host gives a tempo (playing or stopped: it is followed either way)
    double ppq = 0;             // quarter notes at the block's first sample
    double bpm = 170;
};

struct MixParams {
    float kick = 0.85f, drums = 0.7f, brk = 0.8f, master = 0.8f;
    float brkPitch = 0;      // semitones
    float brkFilter = 0;     // -1 lowpass .. 0 open .. 1 highpass
    float duck = 0.35f;      // 0..1
    float swing = 0;         // 0..1 (an odd 16th late by up to a third of one)
    float tempo = 170;       // the tempo when the host doesn't give one
    bool brkKeep = false;    // KEEP PITCH: the break's slices at their own speed whatever the tempo
    float duckRelMs = 70;    // how fast the break comes back after a kick
    int duckSpare = 0;       // DS_*: the break's slices of those roles left whole by the DUCK (the FM-1's D SPARE)
    float brkReso = 0.2f;    // the DJ filter's resonance, 0..1
    // CROSS: a kick landing with a snare gives way to it (its attack lowered, its tail kept), as the FM-1's
    float crossAmt = 0;      // 0..1 how far it goes down (0: off)
    float crossLen = 30;     // ms held down
    float crossRet = 40;     // ms back
    int crossOn = 0;         // 0 the break's snares, 1 the SNARE lane, 2 both, 3 any hit
    // BREAK MIX: the break's own kicks, snares, hats louder or quieter (dB; -30 off), and when (BM_*)
    float bmKick = 0, bmSnare = 0, bmHat = 0;
    int bmActive = 0;
    // CHAOS (Chaos.h): heard always, or only on the CHS key (chaosOnKey)
    ChaosParams chaos;
    bool chaosOnKey = false;
    FxSlot fx[4];   // the FX chain (Fx.h), in order
    // the black keys' settings (the FM-1's): when a roll starts (RS_*), KILL BREAK's way (KB_*), KIL's LINK to an FX slot
    int rollStart = 0;
    int kbrMode = 0;
    int kilLink = 0;       // 0 OFF, 1..4 the slot
    int kilLinkMode = 0;   // 0 the slot off while the kicks are killed, 1 on only then
};
enum RollStart { RS_GRID, RS_NOW, RS_8TH, RS_BEAT, RS_N };
enum DuckSpare { DS_OFF, DS_SNARE, DS_HAT, DS_BOTH, DS_N };
enum KbrMode { KB_CUT, KB_FADE, KB_N };
enum BreakMixActive { BM_OFF, BM_WITH_KICK, BM_NO_KICK, BM_ALWAYS, BM_ON_KICK, BM_ON_5_13, BM_N };
inline const char* bmActiveName(int i) {
    static const char* N[BM_N] = {"OFF", "WITH KICK", "NO KICK", "ALWAYS", "ON KICK", "ON 5+13"};
    return N[i < 0 || i >= BM_N ? 0 : i];
}
inline float bmGain(float db) { return db <= -29.9f ? 0.0f : std::pow(10.0f, db / 20.0f); }

// the black keys' functions (the FM-1's, by their short names): a bit each in Engine's live masks
enum PadFn {
    PF_NONE, PF_R8, PF_R16, PF_R32, PF_REV, PF_HLF, PF_FRZ, PF_GAT, PF_VNL, PF_DUB, PF_RND,
    PF_KIL, PF_KBR, PF_X2, PF_X4, PF_TRI, PF_BMX, PF_CHS,
    PF_RISE, PF_DIVE, PF_RADIO, PF_JET, PF_PAN, PF_BOOM, PF_N
};
inline const char* padShort(int f) {
    static const char* N[PF_N] = {"-", "R8", "R16", "R32", "REV", "HLF", "FRZ", "GAT", "VNL", "DUB", "RND", "KIL", "KBR", "X2", "X4", "TRI", "BMX", "CHS", "RISE", "DIVE", "RADIO", "JET", "PAN", "BOOM"};
    return N[f < 0 || f >= PF_N ? 0 : f];
}
inline const char* padLong(int f) {
    static const char* N[PF_N] = {"NOTHING", "ROLL 1/8", "ROLL 1/16", "ROLL 1/32", "REVERSE", "HALF SPEED", "FREEZE", "GATE", "VINYL STOP",
                                  "DUB ECHO", "RANDOM SLICES", "KILL KICK", "KILL BREAK", "KICKS X2", "KICKS X4", "KICKS TRIPLETS", "BREAK MIX ON", "CHAOS ON / OFF",
                                  "RISE", "DIVE", "RADIO", "JET", "PAN", "BOOM"};
    return N[f < 0 || f >= PF_N ? 0 : f];
}
constexpr uint32_t pfBit(int f) { return 1u << f; }
inline const char* crossOnName(int i) { static const char* N[4] = {"BREAK SNARE", "SNARE LANE", "BOTH SNARES", "ANY HIT"}; return N[i & 3]; }

class Engine {
public:
    // set by the UI thread (or the MIDI in the audio thread)
    std::atomic<int> heldSlice{-1};     // a slice played by hand, -1 none
    std::atomic<int> roll{0};           // 0 off, 1 1/8, 2 1/16, 3 1/32
    std::atomic<bool> killKick{false}, killBreak{false};
    std::atomic<uint32_t> liveUi{0}, liveMidi{0};   // the black keys held or latched (pfBit), from the window and from MIDI
    std::atomic<uint32_t> liveNow{0};               // what is on (the keys' lights)
    std::atomic<bool> internalPlay{false};
    std::atomic<int> nextPattern{-1};   // asked: in at the pattern's end (or at once when stopped)
    std::atomic<int> audition{-1};      // a drum heard once: 0 kick, 1 snare, 2 hat, 3 clap
    std::atomic<bool> seqMute{false};   // MIDI ONLY: the pattern plays nothing, the notes play everything
    std::atomic<const Break*> wantBreak{nullptr};
    std::atomic<const SampleData*> wantSample[4] = {};   // kick snare hat clap; nullptr the synthesis
    PatternQueue queue;
    // read by the UI thread
    std::atomic<int> patStep{-1}, patternNow{0};
    std::atomic<const Break*> wantBreakB{nullptr};   // SPLIT's B for the pattern playing (nullptr: none)
    std::atomic<long> chaosLoops{0};   // the break lane's loops so far (CHAOS's EVOLVE; the window reads it)
    std::atomic<bool> chaosHeard{false};
    std::atomic<float> brkPos{-1}, peakL{0}, peakR{0}, tempoNow{170}, limitGain{1};
    std::atomic<int> crossHits{0};   // kicks CROSS lowered (the window flashes)
    // outputs of their own (the DAW's mixer): 0 kick, 1 drums, 2 break; an element sent there leaves the main mix
    std::atomic<bool> stemOn[3] = {};
    // the samples the sound comes out late by: the kick's filter (its 4x down to 1x), the limiter's look-ahead
    int latency() const { return kKickLag + lim.latency(); }
    static constexpr int kKickLag = 16;

    void prepare(float sampleRate, int maxBlock) {
        fs = sampleRate;
        kick.prepare(fs);
        for (int d = 0; d < 3; ++d) { drum[d].setKind((DrumKind)d); drum[d].prepare(fs); }
        brk.prepare(fs);
        brkB.prepare(fs);
        bp = &brk;
        auto sz = (size_t)std::max(maxBlock, 16);
        bufKR.assign(sz, 0);
        for (auto& u : fxu) u.prepare(fs);
        bufK.assign(sz, 0); bufDL.assign(sz, 0); bufDR.assign(sz, 0); bufL.assign(sz, 0); bufR.assign(sz, 0);
        flt.reset(); fltR.reset();
        lim.prepare(fs);
        for (auto* d : {&dDL, &dDR, &dBL, &dBR}) { d->set(kKickLag); d->reset(); }
        for (auto& d : dStem) { d.set(lim.latency()); d.reset(); }
        duckRel = 1.0f - std::exp(-1.0f / (0.07f * fs));
        fltK = 1.0f - std::exp(-1.0f / (0.015f * fs));
        gateK = 1.0f - std::exp(-1.0f / (0.0015f * fs));
        dub.prepare(fs);
        arp.prepare(fs);
        running = false;
        nEv = 0;
    }
    void setKick(const KickParams& p) { knobKick = p; }   // the knobs' kick (a pattern may play a memory instead)
    KickQueue kickMems;   // M1-M8 from the UI (idx 0..7)
    std::atomic<int> kickPlaying{0};   // 0 the knobs, 1..8 a memory (the window)
    void setDrum(int d, const DrumParams& p) { drum[d].setParams(p); }
    void setMix(const MixParams& m) { mix = m; }
    const Pattern& pattern(int i) const { return pats[i]; }   // (the audio thread's copy: tests)
    // a hit now, from the audio thread (MIDI): 0 kick, 1 snare, 2 hat, 3 clap
    void hit(int d, float vel, bool open = false) { drumHit(d, vel, open, 0.0f); }
    // a slice now, as a sampler plays it (MIDI ONLY): it rings until the next one, a note-off doesn't cut it
    void playSlice(int s, float vel) {
        if (kbNow) return;
        PlayOpt o;
        o.gain = std::min(1.27f, vel * 1.27f);
        bp->play(s, 0.0f, o);
        crossBreak(s);
    }

    // renders n samples into l, r (overwritten); n at most prepare's maxBlock. stems: 6 channels (kick, drums, break,
    // each L R) or nullptr; a channel nullptr is skipped
    void process(float* l, float* r, int n, const Transport& tr, float* const* stems = nullptr) {
        if (n > (int)bufK.size()) n = (int)bufK.size();
        queue.drain([this](int i, const Pattern& p) { if (i >= 0 && i < kPatterns) pats[i] = p; });
        kickMems.drain([this](int i, const KickParams& k) { if (i >= 0 && i < kKickMems) { kmem[i] = k; kmemSet[i] = true; } });
        chooseKick();
        if (const Break* b = wantBreak.load(); b != brk.get()) brk.setBreak(b);
        if (const Break* b = wantBreakB.load(); b != brkB.get()) { brkB.setBreak(b); if (!b) bp = &brk; }
        if (kick.sample() != wantSample[0].load()) kick.setSample(wantSample[0].load());
        for (int d = 0; d < 3; ++d) if (drum[d].sample() != wantSample[d + 1].load()) drum[d].setSample(wantSample[d + 1].load());
        std::fill(bufK.begin(), bufK.begin() + n, 0.0f);
        std::fill(bufDL.begin(), bufDL.begin() + n, 0.0f); std::fill(bufDR.begin(), bufDR.begin() + n, 0.0f);
        std::fill(bufL.begin(), bufL.begin() + n, 0.0f); std::fill(bufR.begin(), bufR.begin() + n, 0.0f);

        double bpm = (tr.hostPlaying || tr.hostTempo) && tr.bpm > 20 ? tr.bpm : (double)mix.tempo;
        tempoNow.store((float)bpm);
        brk.setSpeed((float)bpm, mix.brkPitch, mix.brkKeep);
        brkB.setSpeed((float)bpm, mix.brkPitch, mix.brkKeep);
        {   // BREAK MIX: heard per its ACTIVE (ON 5+13: with the kicks, as the FM-1's)
            int act = bmxNow ? (int)BM_ALWAYS : mix.bmActive;
            bool kk = kkNow, on = act == BM_ALWAYS || act == BM_ON_KICK ||
                                             ((act == BM_WITH_KICK || act == BM_ON_5_13) && !kk) || (act == BM_NO_KICK && kk);
            for (BreakPlayer* p2 : {&brk, &brkB}) {
                if (on) p2->setRoleGains(bmGain(mix.bmKick), bmGain(mix.bmSnare), bmGain(mix.bmHat));
                else p2->setRoleGains(1, 1, 1);
            }
        }
        per = bpm / 60.0 * 4.0 / fs;   // 16ths a sample
        duckRel = 1.0f - std::exp(-1.0f / (std::max(5.0f, mix.duckRelMs) * 0.001f * fs));
        bool play = tr.hostPlaying || internalPlay.load();

        updateLive();
        int a = audition.exchange(-1);
        if (a >= 0) drumHit(a, 0.9f, false, 0.0f);
        // a slice played by hand comes in at once; let go, the pattern takes over at its next step (stopped: silence)
        int held = heldSlice.load();
        if (held >= 0 && held != handSlice) { bp->play(held); handSlice = held; }
        if (held < 0 && handSlice >= 0) { handSlice = -1; if (!running) stopBreak(); }

        if (!play) {
            if (running) { stopBreak(); bp = &brk; running = false; patStep.store(-1); nEv = 0; }
            int np = nextPattern.exchange(-1);
            if (np >= 0) patternNow.store(np);
            pos = 0;
            render(0, n);
        } else {
            double p0 = tr.hostPlaying ? tr.ppq * 4.0 : pos;
            if (!running || std::fabs(p0 - pos) > 0.01) start(p0);   // a start, or the host jumped (a loop, a seek)
            pos = p0;
            int i = 0;
            for (;;) {
                double tStep = stepTime(nextStep), tRoll = rollAt >= 0 ? rollAt : 1e18, tEv = nEv ? ev[0].t : 1e18;
                double tFrz = frzAt >= 0 ? frzAt : 1e18, tTri = triAt >= 0 ? triAt : 1e18;
                double t = std::min({tStep, tRoll, tEv, tFrz, tTri});
                double dt = (t - pos) / per;   // samples until the next event
                if (std::ceil(dt - 1e-9) >= n - i) { render(i, n - i); pos += (n - i) * per; break; }
                int m = std::max(0, (int)std::ceil(dt - 1e-9));
                if (m > 0) { render(i, m); i += m; pos += m * per; }
                if (tFrz <= t) { if (!kbCut) bp->playAt(frzPos); frzAt += 0.5; }   // FREEZE: its 32nd again
                else if (tTri <= t) { drumHit(0, 0.85f, false, 0.0f); triAt += 4.0 / 3.0; }   // TRI: an 8th triplet
                else if (tEv <= tStep && tEv <= tRoll) fireEvent();
                else if (tRoll <= tStep) rollHit();
                else { onStep(nextStep, 0.0); ++nextStep; }
            }
        }
        // the mix: the drums and the break wait for the kick (its filter's delay), then the limiter; an element on an
        // output of its own leaves the main mix and goes there as the main would play it (the same delay)
        // the FX chain: each slot on its target, in order (the KICK stereo from its first slot on; MIX after the sum)
        bool kSt = false, anyMix = false;
        for (int s = 0; s < 4; ++s) {
            fxu[s].set(mix.fx[s], bpm);
            fxu[s].setGate(mix.kilLink == s + 1 ? ((mix.kilLinkMode == 0) == kkNow ? 0.0f : 1.0f) : 1.0f);   // KIL's LINK
            if (!fxu[s].active()) continue;
            switch (mix.fx[s].target) {
            case FT_BREAK: fxu[s].run(bufL.data(), bufR.data(), n); break;
            case FT_DRUMS: fxu[s].run(bufDL.data(), bufDR.data(), n); break;
            case FT_KICK:
                if (!kSt) { std::copy(bufK.begin(), bufK.begin() + n, bufKR.begin()); kSt = true; }
                fxu[s].run(bufK.data(), bufKR.data(), n);
                break;
            default: anyMix = true; break;
            }
        }
        const float* kRight = kSt ? bufKR.data() : bufK.data();
        float pl = 0, pr = 0, gmin = 1;
        float kg = mix.kick, dg = mix.drums, bg = mix.brk, mg = mix.master;
        bool so[3] = {stemOn[0].load(), stemOn[1].load(), stemOn[2].load()};
        // the DUCK's SPARE: while the slice sounding has a role spared, the duck lets it through (5 ms each way); the
        // break's own delay (kKickLag) is short beside it
        uint8_t spMask = mix.duckSpare == DS_SNARE ? R_S : mix.duckSpare == DS_HAT ? R_H : mix.duckSpare == DS_BOTH ? (uint8_t)(R_S | R_H) : 0;
        float spT = spMask && (bp->rolesSounding() & spMask) ? 1.0f : 0.0f, spK = 1.0f - std::exp(-1.0f / (0.005f * fs));
        for (int i = 0; i < n; ++i) {
            if (spT > 0 || spareG > 0) { spareG += (spT - spareG) * spK; if (spareG < 1e-4f && spT == 0) spareG = 0; }
            float b = duckG + (1.0f - duckG) * spareG;
            duckG += (1.0f - duckG) * duckRel;
            float kL = bufK[(size_t)i] * kg * mg, kR = kRight[i] * kg * mg;
            float dL = dDL.run(bufDL[(size_t)i]) * dg * mg, dR = dDR.run(bufDR[(size_t)i]) * dg * mg;
            float bL = dBL.run(bufL[(size_t)i]) * bg * b * mg, bR = dBR.run(bufR[(size_t)i]) * bg * b * mg;
            l[i] = (so[0] ? 0 : kL) + (so[1] ? 0 : dL) + (so[2] ? 0 : bL);
            r[i] = (so[0] ? 0 : kR) + (so[1] ? 0 : dR) + (so[2] ? 0 : bR);
            if (stems) {
                float st[6] = {kL, kR, dL, dR, bL, bR};
                for (int c = 0; c < 6; ++c) if (stems[c]) stems[c][i] = dStem[c].run(st[c]);
            }
        }
        if (anyMix)
            for (int s = 0; s < 4; ++s) if (fxu[s].active() && mix.fx[s].target == FT_MIX) fxu[s].run(l, r, n);
        for (int i = 0; i < n; ++i) {
            float L = l[i], R = r[i];
            gmin = std::min(gmin, lim.run(L, R));
            l[i] = L; r[i] = R;
            pl = std::max(pl, std::fabs(L)); pr = std::max(pr, std::fabs(R));
        }
        peakL.store(std::max(pl, peakL.load() * 0.9f)); peakR.store(std::max(pr, peakR.load() * 0.9f));
        limitGain.store(gmin);
        brkPos.store(brk.position());
    }

private:
    struct Ev { double t; int kind; float vel; int slice; PlayOpt o; bool open; float pitch; };   // kind 0..3 drums, 4 break
    double stepTime(long k) const { return (double)k + ((k & 1) ? mix.swing / 3.0 : 0.0); }
    void addEv(const Ev& e) {
        if (nEv >= kEv) return;
        int i = nEv++;
        while (i > 0 && ev[i - 1].t > e.t) { ev[i] = ev[i - 1]; --i; }
        ev[i] = e;
    }
    void fireEvent() {
        Ev e = ev[0];
        for (int i = 1; i < nEv; ++i) ev[i - 1] = ev[i];
        --nEv;
        if (e.kind == 4) { if (!kbCut && handSlice < 0 && rollNow == 0 && !breakHeld()) { bp->play(e.slice, 0.0f, e.o); crossBreak(e.slice); } }
        else drumHit(e.kind, e.vel, e.open, e.pitch);
    }
    void drumHit(int d, float vel, bool open, float pitch) {
        if (d == 0) { if (!kkNow) { kick.trigger(vel, pitch); duckG = 1.0f - 0.9f * mix.duck; crossKick(); } }
        else if (d >= 1 && d <= 3) {
            drum[d - 1].trigger(vel, open, pitch);
            if ((d == 1 && (mix.crossOn == 1 || mix.crossOn == 2)) || mix.crossOn == 3) crossSnare();
        }
    }
    // CROSS: a kick and a snare within 12.5 ms of each other: the kick goes down AMOUNT (1 ms in), held LENGTH, back
    // over RETURN; from where the kick is heard (its filter's delay later)
    void crossKick() { kickAt = absT; if (absT - snareAt <= near()) crossStart(); }
    void crossSnare() { snareAt = absT; if (absT - kickAt <= near()) crossStart(); }
    void crossBreak(int sl) {
        const Break* b = bp->get();
        if (!b || mix.crossAmt <= 0) return;
        bool sn = sl >= 0 && sl < 128 && (b->roles[(size_t)sl] & R_S);
        if ((sn && (mix.crossOn == 0 || mix.crossOn == 2)) || mix.crossOn == 3) crossSnare();
    }
    int64_t near() const { return (int64_t)(0.0125f * fs); }
    void crossStart() {
        if (mix.crossAmt <= 0.001f) return;
        xbAt = std::max(absT, kickAt + kKickLag);
        xbOn = true;
        crossHits.fetch_add(1);
    }
    float crossGain(int64_t s) {   // the kick's gain at sample s
        if (!xbOn || s < xbAt) return 1.0f;
        float t = (float)(s - xbAt) / fs * 1000.0f, lo = 1.0f - mix.crossAmt;
        if (t < 1.0f) return 1.0f - (1.0f - lo) * t;
        if (t < 1.0f + mix.crossLen) return lo;
        float r = (t - 1.0f - mix.crossLen) / std::max(1.0f, mix.crossRet);
        if (r >= 1.0f) { xbOn = false; return 1.0f; }
        float sm = r * r * (3 - 2 * r);
        return lo + (1.0f - lo) * sm;
    }
    void start(double p0) {
        running = true;
        nEv = 0;
        int np = nextPattern.exchange(-1);
        if (np >= 0) { patternNow.store(np); chooseKick(); }
        bp = &brk;
        // the pattern lines up with the host's bars: its start the last multiple of its length
        long k = (long)std::floor(p0);
        long M = pats[patternNow.load()].master();
        k0 = k - (((k % M) + M) % M);
        // the first step at or after p0; mid-step, the break comes in at its place in that step
        if (stepTime(k) < p0 - 1e-9) {
            double frac = (p0 - stepTime(k)) / std::max(1e-9, stepTime(k + 1) - stepTime(k));
            onStep(k, frac);
            nextStep = k + 1;
        } else nextStep = k;
        rollAt = -1;
        if (frzNow) frzAt = p0;
        if (triNow) triAt = std::ceil(p0 / 4.0) * 4.0;
    }
    bool chance(const Step& s) { return s.chance >= 100 || (rng.next() * 0.5f + 0.5f) * 100.0f < (float)s.chance; }
    int pickSlice(const Pattern& P, uint8_t role, int loopSlice, long ps) {
        const Break* b = bp->get();
        if (!b) return -1;
        int n = b->slices(), cnt = 0, last = -1, first = -1;
        for (int s = 0; s < n; ++s) if (b->roles[(size_t)s] & role) { if (first < 0) first = s; last = s; ++cnt; }
        if (cnt == 0) return -1;
        auto nth = [&](int want) {
            for (int s = 0; s < n; ++s) if ((b->roles[(size_t)s] & role) && want-- == 0) return s;
            return first;
        };
        switch (P.pick) {
        case PK_FIRST: return first;
        case PK_CYCLE: return nth(cyc[role >> 1]++ % cnt);
        case PK_RANDOM: return nth((int)(((uint32_t)ps * 2654435761u ^ (uint32_t)role * 40503u) >> 8) % cnt);
        default:   // FOLLOW: the role's last slice at or before where the loop is
            for (int s = std::min(loopSlice, n - 1); s >= 0; --s) if (b->roles[(size_t)s] & role) return s;
            return last;
        }
    }
    void onStep(long k, double frac) {
        bool atStart = frac <= 0.0;
        long ps = k - k0;
        int M = pats[patternNow.load()].master();
        if (ps >= M || ps < 0) {   // the pattern's end: the one asked comes in, else it goes round
            int np = nextPattern.exchange(-1);
            if (np >= 0 && np != patternNow.load()) { patternNow.store(np); for (int& c : cyc) c = 0; chooseKick(); }
            k0 = k;
            ps = 0;
        }
        patStep.store((int)ps);
        const Pattern& P = pats[patternNow.load()];
        double t16 = stepTime(k), len16 = stepTime(k + 1) - t16;
        float stepLen = (float)(len16 / per);
        if (seqMute.load()) return;   // MIDI ONLY: the notes play
        if (atStart) {
            static const int DL[4] = {L_KICK, L_SNARE, L_HAT, L_CLAP};
            for (int d = 0; d < 4; ++d) {
                const Step& s = P.at(DL[d], ps);
                if (d == 0 && (x2Now || x4Now || triNow)) {   // the kicks doubled, on every step, or in triplets (TRI's own clock)
                    if (triNow) continue;
                    bool here = s.v != 0, before = P.at(L_KICK, ps + P.len[L_KICK] - 1).v != 0;
                    if (x4Now || here || (x2Now && before)) drumHit(0, s.v ? (float)s.vel / 127.0f : 0.8f, false, (float)s.pitch);
                    continue;
                }
                if (!s.v || !chance(s)) continue;
                float vel = (float)s.vel / 127.0f;
                bool open = d == 2 && (s.flags & SF_OPEN);
                drumHit(d, vel, open, (float)s.pitch);
                for (int j = 1; j < s.rat; ++j)
                    addEv({t16 + len16 * j / s.rat, d, vel * (1.0f - 0.08f * (float)j / s.rat), 0, PlayOpt(), open, (float)s.pitch});
            }
        }
        // the break: a slice by hand holds; a live roll repeats the step's slice; KILL BREAK silences it
        if (handSlice >= 0) return;
        // SPLIT: the break lane's even bars (2, 4) from break B when the pattern has one, with B's own Slice Map
        bool switched = false;
        if (rollNow == 0 && !breakHeld()) {
            BreakPlayer* want = brkB.get() && ((ps % P.len[L_BREAK]) / 16) % 2 == 1 ? &brkB : &brk;
            if (want != bp) { bp->stop(); bp = want; switched = true; }
        }
        const Break* b = bp->get();
        int ns = b ? b->slices() : kMaxSteps;
        int loopSlice = (int)((ps % P.len[L_BREAK]) % ns);
        const Step* src = nullptr;
        int sl = -1;
        bool hold = false;
        static const int RL[3] = {L_BS, L_BK, L_BH};
        static const uint8_t RB[3] = {R_S, R_K, R_H};
        for (int j = 0; j < 3 && sl < 0; ++j) {
            const Step& s = P.at(RL[j], ps);
            if (s.v && chance(s)) { sl = pickSlice(P, RB[j], loopSlice, ps); if (sl >= 0) src = &s; }
        }
        if (sl < 0) {
            const Step& s = P.at(L_BREAK, ps);
            src = &s;
            if (s.v == BK_REST) sl = -2;
            else if (s.v == BK_HOLD || !chance(s)) hold = true;
            else sl = s.v == BK_LOOP ? loopSlice : (int)(s.v - BK_SLICE0) % ns;
        }
        const Step& fxs = P.at(L_BFX, ps);
        int fx = fxs.v && fxs.v < BFX_N && chance(fxs) ? (int)fxs.v : (int)BFX_NONE;
        if (rollNow > 0) {
            if (rollAt < 0) {   // armed: it begins on this step, or waits (the break holding) for the next 8th or beat
                if ((mix.rollStart == RS_8TH && ps % 2) || (mix.rollStart == RS_BEAT && ps % 4)) return;
                rollSlice = sl >= 0 ? sl : bp->sliceSounding() >= 0 ? bp->sliceSounding() : loopSlice;
                rollAt = t16;
            }
            return;   // rollHit plays it
        }
        rollAt = -1;
        if (kbCut || sl == -2) { stopBreak(); return; }
        if (breakHeld()) return;   // HALF SPEED, VINYL, FREEZE hold the break as it is
        if (rndNow && sl >= 0) sl = (int)((rng.next() * 0.5f + 0.5f) * (float)ns) % ns;   // RANDOM: any slice
        if (switched && hold && sl != -2) { hold = false; sl = loopSlice; }   // (a HOLD over the switch: B's own slice)
        if (hold && atStart) { if (fx) bp->fxNow(fx, stepLen); return; }
        if (hold) sl = loopSlice;   // (coming in mid-step on a HOLD: the loop's own)
        int rat = std::max<int>(1, src->rat);
        bool chRev = false;
        if (!hold && !rndNow && b) {   // CHAOS: another slice of its role, turned round, rolled (the same every loop)
            ChaosParams cp;
            if (chaosNow(cp)) {
                int bl = std::max<int>(1, P.len[L_BREAK]);
                long loops = k >= 0 ? k / bl : -((-k + bl - 1) / bl);   // from the host's own position: the same in every playback
                chaosLoops.store(loops);
                ChaosHit h = chaosAt(cp, b->roles.data(), ns, sl, (int)(ps % bl), bl, chaosEpoch(cp, loops));
                sl = h.slice; chRev = h.rev;
                if (h.kind & CH_ROLL) rat = std::max(rat, h.rat);
            }
        }
        PlayOpt o;
        o.pitch = (float)src->pitch;
        o.rev = (((src->flags & SF_REV) != 0) != revNow) != chRev;   // REVERSE turns every slice round
        o.gain = std::min(1.27f, (float)src->vel / 100.0f);
        o.fx = fx;
        o.stepLen = stepLen / (float)rat;
        int bmAct = bmxNow ? (int)BM_ALWAYS : mix.bmActive;
        if (bmAct == BM_ON_KICK) o.mixRoles = P.at(L_KICK, ps).v && !kkNow ? (uint8_t)7 : (uint8_t)0;
        else if (bmAct == BM_ON_5_13) o.mixRoles = (uint8_t)(R_K | R_H | ((ps % 16 == 4 || ps % 16 == 12) ? R_S : 0));
        bp->play(sl, (float)frac, o);
        if (atStart) crossBreak(sl);
        if (atStart)
            for (int j = 1; j < rat; ++j) addEv({t16 + len16 * j / rat, 4, 0, sl, o, false, 0});
    }
    void rollHit() {
        int r = rollNow;
        if (r <= 0) { rollAt = -1; return; }
        if (!kbCut) bp->play(rollSlice);
        double len = r == 1 ? 2.0 : r == 2 ? 1.0 : 0.5;
        rollAt += len;
    }
    void render(int i, int m) {
        kick.render(bufK.data() + i, m);
        if (xbOn) for (int j = 0; j < m; ++j) bufK[(size_t)(i + j)] *= crossGain(absT + j);
        absT += m;
        for (Drum& d : drum) d.render(bufDL.data() + i, bufDR.data() + i, m);
        brk.render(bufL.data() + i, bufR.data() + i, m, 1.0f);
        if (brkB.get()) brkB.render(bufL.data() + i, bufR.data() + i, m, 1.0f);
        bool kbFade = kbNow && mix.kbrMode == KB_FADE;
        if (kbFade || kbG < 1.0f) {   // KILL BREAK as a FADE: out over a quarter of a bar, back in 5 ms (CUT stops it outright)
            float down = (float)(per / 4.0), up = 1.0f / (0.005f * fs);
            for (int j = i; j < i + m; ++j) {
                kbG = kbFade ? std::max(0.0f, kbG - down) : std::min(1.0f, kbG + up);
                bufL[(size_t)j] *= kbG; bufR[(size_t)j] *= kbG;
            }
        }
        // the DJ filter: left a lowpass from 20 kHz down, right a highpass from 20 Hz up
        float f = mix.brkFilter;
        if (std::fabs(f) > 0.02f || std::fabs(fltSm) > 0.02f) {
            for (int j = i; j < i + m; ++j) {
                fltSm += (f - fltSm) * fltK;
                if (((j - i) & 15) == 0) {
                    float a = std::fabs(fltSm);
                    float hz = fltSm < 0 ? 20000.0f * std::pow(0.005f, a) : 20.0f * std::pow(150.0f, a);
                    float q = 0.6f + 5.0f * mix.brkReso * mix.brkReso;
                    flt.set(fs, hz, q); fltR.set(fs, hz, q);
                }
                float lo, bp, hi, lo2, bp2, hi2;
                flt.run(bufL[(size_t)j], lo, bp, hi); fltR.run(bufR[(size_t)j], lo2, bp2, hi2);
                bufL[(size_t)j] = fltSm < 0 ? lo : hi; bufR[(size_t)j] = fltSm < 0 ? lo2 : hi2;
            }
        }
        // GATE: the break open the first half of each 16th
        if (gatNow || gateG < 0.999f) {
            for (int j = 0; j < m; ++j) {
                double ph = pos + (double)j * per;
                float tgt = !gatNow || ph - std::floor(ph) < 0.5 ? 1.0f : 0.0f;
                gateG += (tgt - gateG) * gateK;
                bufL[(size_t)(i + j)] *= gateG; bufR[(size_t)(i + j)] *= gateG;
            }
        }
        // the ARP's effects on the break (RISE DIVE RADIO JET PAN BOOM), as their keys hold them
        arp.run(bufL.data() + i, bufR.data() + i, m, arpOn, per);
        // DUB: the break thrown into the echo (3/16) while held, its tail ringing on
        dub.run(bufL.data() + i, bufR.data() + i, m, dubNow ? 1.0f : 0.0f, (float)(3.0 / per));
    }
    // the black keys: what is on now, and what each press or release starts
    bool breakHeld() const { return halfNow || vnlNow || frzNow; }
    void stopBreak() { brk.stop(); brkB.stop(); }
    void rampBoth(float m, float samples) { brk.rampSpeed(m, samples); brkB.rampSpeed(m, samples); }
    // the kick: the knobs', or the memory the pattern playing asks for (each block, and as a new pattern comes in)
    void chooseKick() {
        int km = pats[patternNow.load()].kick;
        bool mem = km >= 1 && km <= kKickMems && kmemSet[km - 1];
        kick.setParams(mem ? kmem[km - 1] : knobKick);
        kickPlaying.store(mem ? km : 0);
    }
    // CHAOS heard now: with its AMOUNT, ALWAYS (CHS mutes it) or ON THE KEY (CHS plays it); AMOUNT 0: CHS plays it at 40 %
    bool chaosNow(ChaosParams& cp) const {
        cp = mix.chaos;
        if (cp.amount <= 0.0f) { cp.amount = 0.4f; return chsNow; }
        return mix.chaosOnKey ? chsNow : !chsNow;
    }
    void updateLive() {
        uint32_t lm = liveUi.load() | liveMidi.load();
        uint32_t on = lm & ~prevLive, off = prevLive & ~lm;
        prevLive = lm;
        liveNow.store(lm);
        auto has = [lm](int f) { return (lm & pfBit(f)) != 0; };
        int r = roll.load(), wasRoll = rollNow;
        rollNow = r ? r : has(PF_R32) ? 3 : has(PF_R16) ? 2 : has(PF_R8) ? 1 : 0;
        if (rollNow > 0 && wasRoll == 0 && mix.rollStart == RS_NOW && running && !kbCut) {   // NOW: from where the break is
            int sd = bp->sliceSounding();
            const Break* b = bp->get();
            rollSlice = sd >= 0 ? sd : (int)std::floor(pos) % std::max(1, b ? b->slices() : 32);
            rollAt = pos;
        }
        kkNow = killKick.load() || has(PF_KIL);
        kbNow = killBreak.load() || has(PF_KBR);
        bool wasCut = kbCut;
        kbCut = kbNow && mix.kbrMode == KB_CUT;
        if (kbCut && !wasCut) stopBreak();   // CUT: out at the press
        revNow = has(PF_REV); gatNow = has(PF_GAT); dubNow = has(PF_DUB); rndNow = has(PF_RND); bmxNow = has(PF_BMX);
        x2Now = has(PF_X2); x4Now = has(PF_X4); chsNow = has(PF_CHS);
        arpOn = 0;
        for (int a = 0; a < AX_N; ++a) if (has(PF_RISE + a)) arpOn |= 1u << a;
        { ChaosParams cp; chaosHeard.store(chaosNow(cp)); }
        // HALF SPEED: what plays runs on at half its speed (none: the break from where the loop is), the steps quiet
        if (on & pfBit(PF_HLF)) { halfNow = true; rampBoth(0.5f, 0.002f * fs); if (bp->voicePos() < 0 && running) bp->play((int)std::floor(pos)); }
        if (off & pfBit(PF_HLF)) { halfNow = false; rampBoth(vnlNow ? bp->speedMul() : 1.0f, 0.002f * fs); }
        // VINYL: down to a stop over a beat, held there; let go, back up over 80 ms and on with the steps
        if (on & pfBit(PF_VNL)) { vnlNow = true; rampBoth(0.0f, (float)(4.0 / per)); }
        if (off & pfBit(PF_VNL)) { vnlNow = false; rampBoth(halfNow ? 0.5f : 1.0f, 0.08f * fs); }
        // FREEZE: where the break is, its 32nd over and over
        if (on & pfBit(PF_FRZ)) {
            frzNow = true;
            frzPos = bp->voicePos();
            if (frzPos >= 0) { bp->playAt(frzPos); frzAt = pos + 0.5; } else frzAt = -1;
        }
        if (off & pfBit(PF_FRZ)) { frzNow = false; frzAt = -1; }
        // TRI: the pattern's kicks out, a kick every 8th triplet from the next beat
        if (on & pfBit(PF_TRI)) { triNow = true; triAt = running ? std::ceil(pos / 4.0) * 4.0 : -1; }
        if (off & pfBit(PF_TRI)) { triNow = false; triAt = -1; }
    }

    float fs = 44100;
    Kick kick;
    Drum drum[3];
    BreakPlayer brk, brkB;   // A, and SPLIT's B
    BreakPlayer* bp = &brk;  // the one the steps play
    MixParams mix;
    Pattern pats[kPatterns];
    std::vector<float> bufK, bufKR, bufDL, bufDR, bufL, bufR;
    FxUnit fxu[4];
    Svf flt, fltR;
    Limiter lim;
    Delay<64> dDL, dDR, dBL, dBR;
    Delay<512> dStem[6];
    Rng rng;
    float fltSm = 0, fltK = 0.001f, duckG = 1, duckRel = 0.0005f;
    bool running = false;
    double pos = 0, rollAt = -1, per = 0.001;
    long nextStep = 0, k0 = 0;
    int rollSlice = 0, handSlice = -1, cyc[3] = {};
    int64_t absT = 0, kickAt = -(1 << 30), snareAt = -(1 << 30), xbAt = 0;
    uint32_t prevLive = 0;
    int rollNow = 0;
    bool chsNow = false;
    bool kbCut = false;
    float kbG = 1.0f, spareG = 0.0f;
    bool kkNow = false, kbNow = false, revNow = false, gatNow = false, dubNow = false, rndNow = false, bmxNow = false;
    bool x2Now = false, x4Now = false, triNow = false, halfNow = false, vnlNow = false, frzNow = false;
    double frzAt = -1, frzPos = 0, triAt = -1;
    float gateG = 1, gateK = 0.01f;
    DubDelay dub;
    KickParams knobKick, kmem[kKickMems];
    bool kmemSet[kKickMems] = {};
    ArpBank arp;
    uint32_t arpOn = 0;
    bool xbOn = false;
    static constexpr int kEv = 96;
    Ev ev[kEv];
    int nEv = 0;
};

}  // namespace lbx
