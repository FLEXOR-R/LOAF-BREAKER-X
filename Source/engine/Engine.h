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
    uint8_t brkA = 0;   // 0 the BREAK selector's, 1..128 a break of the pattern's own
    Step s[L_N][kMaxSteps];
    Pattern() { clear(); }
    void clear() {
        for (int l = 0; l < L_N; ++l) { len[l] = 32; for (Step& x : s[l]) x = Step(); }
        pick = PK_FOLLOW;
        kick = 0;
        brkB = 0;
        brkA = 0;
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
    int duckSpare = 0;       // DS_*: the break's slices of those roles left whole by the DUCK (the FM-1's D SPARE);
                             // RAISED: each as far as BREAK MIX raises its role (+12 dB whole, +6 half, 0 dB or under none)
    // BUILD and DROP (the FM-1's): from the next bar, BARS long; the break's rolls faster each part and / or RISE; the
    // drums kept or quiet; a GAP of silence; the DROP on AFTER's pattern from its start
    int buildBars = 2, buildStyle = 0, buildDrums = 0, buildGap = 2, buildAfter = 0;
    // SHRED (the FM-1's): the end of a bar filled by a move, every N bars (0: only when the SHR key asks), LENGTH 1/4,
    // 1/2 or the whole bar
    int shredMove = 0, shredEvery = 0, shredLen = 0;
    int breakTime = 0;      // 0 NORMAL, 1 HALF, 2 HALF FAST, 3 DOUBLE (the FM-1's BREAK TIME)
    float drumFilter = 0;   // the drums' DJ filter, -1 lowpass .. 0 open .. 1 highpass (the FM-1's DRUM FLT)
    float brkReso = 0.2f;    // the DJ filter's resonance, 0..1
    // CROSS: a kick landing with a snare gives way to it (its attack lowered, its tail kept), as the FM-1's
    float crossAmt = 0;      // 0..1 how far it goes down (0: off)
    float crossLen = 30;     // ms held down
    float crossRet = 40;     // ms back
    int crossOn = 0;         // 0 the break's snares, 1 the SNARE lane, 2 both, 3 any hit, 4 the break's snares BREAK MIX raises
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
    int kilWhat = 0;       // KW_*: what KIL mutes (the FM-1's KIL MUTES)
};
enum KilWhat { KW_KICKS, KW_DRUMS, KW_ALL, KW_N };   // the kicks, the drums (snare hat clap), both
enum RollStart { RS_GRID, RS_NOW, RS_8TH, RS_BEAT, RS_N };
enum DuckSpare { DS_OFF, DS_SNARE, DS_HAT, DS_BOTH, DS_RAISED, DS_N };
enum BuildStyle { BS_BOTH, BS_ROLLS, BS_RISE, BS_N };
enum ShredMove { SH_STUTTER, SH_DRILL, SH_REVERSE, SH_TAPE, SH_OCT, SH_RUSH, SH_N };
inline const char* shredName(int i) {
    static const char* N[SH_N] = {"STUTTER", "DRILL", "REVERSE", "TAPE STOP", "OCT UP", "SNARE RUSH"};
    return N[i < 0 || i >= SH_N ? 0 : i];
}
inline int shredSteps(int len) { static const int L[3] = {4, 8, 16}; return L[len < 0 || len > 2 ? 0 : len]; }
enum BuildDrums { BD_KEEP, BD_NO_KICK, BD_NONE, BD_N };
inline int buildGap16(int g) { static const int G[6] = {0, 1, 2, 4, 8, 16}; return G[g < 0 || g > 5 ? 0 : g]; }
inline const char* buildGapName(int g) { static const char* N[6] = {"OFF", "1/16", "1/8", "1/4", "1/2 BAR", "1 BAR"}; return N[g < 0 || g > 5 ? 0 : g]; }
enum KbrMode { KB_CUT, KB_FADE, KB_N };
enum BreakMixActive { BM_OFF, BM_WITH_KICK, BM_NO_KICK, BM_ALWAYS, BM_ON_KICK, BM_ON_5_13, BM_N };
inline const char* bmActiveName(int i) {
    static const char* N[BM_N] = {"OFF", "KICK PLAYS", "KICK KILLED", "ALWAYS", "ON KICK", "ON 5+13"};
    return N[i < 0 || i >= BM_N ? 0 : i];
}
inline float bmGain(float db) { return db <= -29.9f ? 0.0f : std::pow(10.0f, db / 20.0f); }

// the black keys' functions (the FM-1's, by their short names): a bit each in Engine's live masks
enum PadFn {
    PF_NONE, PF_R8, PF_R16, PF_R32, PF_REV, PF_HLF, PF_FRZ, PF_GAT, PF_VNL, PF_DUB, PF_RND,
    PF_KIL, PF_KBR, PF_X2, PF_X4, PF_TRI, PF_BMX, PF_CHS,
    PF_RISE, PF_DIVE, PF_RADIO, PF_JET, PF_PAN, PF_BOOM, PF_BLD, PF_SHR,
    PF_CRUSH, PF_LOFI, PF_DIST, PF_RING, PF_CHOP, PF_PUMP, PF_N   // (32: the live masks' bits are full; another needs 64 bits)
};
static_assert(PF_N <= 32, "the live masks (pfBit) are 32 bits");
inline const char* padShort(int f) {
    static const char* N[PF_N] = {"-", "R8", "R16", "R32", "REV", "HLF", "FRZ", "GAT", "VNL", "DUB", "RND", "KIL", "KBR", "X2", "X4", "TRI", "BMX", "CHS", "RISE", "DIVE", "RADIO", "JET", "PAN", "BOOM", "BLD", "SHR", "CRUSH", "LO-FI", "DIST", "RING", "CHOP", "PUMP"};
    return N[f < 0 || f >= PF_N ? 0 : f];
}
inline const char* padLong(int f) {
    static const char* N[PF_N] = {"NOTHING", "ROLL 1/8", "ROLL 1/16", "ROLL 1/32", "REVERSE", "HALF SPEED", "FREEZE", "GATE", "VINYL STOP",
                                  "DUB ECHO", "RANDOM SLICES", "KILL KICK", "KILL BREAK", "KICKS X2", "KICKS X4", "KICKS TRIPLETS", "BREAK MIX ON", "CHAOS ON / OFF",
                                  "RISE", "DIVE", "RADIO", "JET", "PAN", "BOOM", "BUILD AND DROP", "SHRED (A FILL AT THE BAR'S END)",
                                  "CRUSH", "LO-FI", "DISTORTION", "RING", "CHOP (32NDS)", "PUMP (THE ARP'S DUCK)"};
    return N[f < 0 || f >= PF_N ? 0 : f];
}
constexpr uint32_t pfBit(int f) { return 1u << f; }
enum CrossOn { XO_BREAK, XO_LANE, XO_BOTH, XO_ANY, XO_BRKMIX, XO_N };
inline const char* crossOnName(int i) {
    static const char* N[XO_N] = {"BREAK SNARE", "SNARE LANE", "BOTH SNARES", "ANY HIT", "BRK MIX SNARE"};
    return N[i < 0 || i >= XO_N ? 0 : i];
}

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
    // each pattern's own break and SPLIT's B (nullptr: the BREAK selector's, none), from the processor each block
    std::atomic<const Break*> patA[kPatterns], patB[kPatterns];
    std::atomic<float> arpSweep[AX_N], arpAmt[AX_N];   // the ARP's effects as they are (the KEYS window)
    Engine() {
        for (int i = 0; i < kPatterns; ++i) { patA[i].store(nullptr); patB[i].store(nullptr); }
        for (int a = 0; a < AX_N; ++a) { arpSweep[a].store(0); arpAmt[a].store(0); }
    }
    std::atomic<long> chaosLoops{0};      // the break lane's loops so far (CHAOS's EVOLVE; the window reads it)
    std::atomic<bool> buildAsk{false};    // the window's BUILD (a key's press does the same): armed, or called off when armed
    std::atomic<bool> shredNow{false};    // a SHRED fill playing (the key's light)
    std::atomic<bool> shredAsk{false};    // a fill asked for (the FM-1's SEQ), as the SHR key's press
    std::atomic<int> sliceNow{-1};        // the slice sounding (the FM-1's key lights)
    std::atomic<int> buildNow{0};         // 0 none, 1 armed, 2 building, 3 the gap
    std::atomic<float> buildDone{0};      // how far through, 0..1 (the window)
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
        gapK = 1.0f - std::exp(-1.0f / (0.003f * fs));
        bState = 0; buildRoll = 0; gapG = 1.0f;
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
        chooseBreak();
        if (kick.sample() != wantSample[0].load()) kick.setSample(wantSample[0].load());
        for (int d = 0; d < 3; ++d) if (drum[d].sample() != wantSample[d + 1].load()) drum[d].setSample(wantSample[d + 1].load());
        std::fill(bufK.begin(), bufK.begin() + n, 0.0f);
        std::fill(bufDL.begin(), bufDL.begin() + n, 0.0f); std::fill(bufDR.begin(), bufDR.begin() + n, 0.0f);
        std::fill(bufL.begin(), bufL.begin() + n, 0.0f); std::fill(bufR.begin(), bufR.begin() + n, 0.0f);

        double bpm = (tr.hostPlaying || tr.hostTempo) && tr.bpm > 20 ? tr.bpm : (double)mix.tempo;
        tempoNow.store((float)bpm);
        float bbpm = (float)(mix.breakTime == 3 ? bpm * 2.0 : mix.breakTime ? bpm * 0.5 : bpm);   // BREAK TIME: the break at
                                          // half the tempo (DOUBLE: twice it)
        brk.setSpeed(bbpm, mix.brkPitch, mix.brkKeep);
        brkB.setSpeed(bbpm, mix.brkPitch, mix.brkKeep);
        {   // BREAK MIX: heard per its ACTIVE (ON 5+13: with the kicks, as the FM-1's)
            int act = bmxNow ? (int)BM_ALWAYS : mix.bmActive;
            bool kk = kkNow, on = act == BM_ALWAYS || act == BM_ON_KICK ||
                                             ((act == BM_WITH_KICK || act == BM_ON_5_13) && !kk) || (act == BM_NO_KICK && kk);
            for (BreakPlayer* p2 : {&brk, &brkB}) {
                if (on) p2->setRoleGains(bmGain(mix.bmKick), bmGain(mix.bmSnare), bmGain(mix.bmHat));
                else p2->setRoleGains(1, 1, 1);
            }
            const float db[3] = {mix.bmKick, mix.bmSnare, mix.bmHat};   // (the DUCK's SPARE RAISED: each role's share)
            for (int k = 0; k < 3; ++k) bmShare[k] = on ? std::clamp(db[k] / 12.0f, 0.0f, 1.0f) : 0.0f;
            bmSnUp = on && mix.bmSnare > 0.0f;   // (CROSS's BRK MIX SNARE: the snares BREAK MIX raises)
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
            if (running) {
                stopBreak(); bp = &brk; running = false; patStep.store(-1); nEv = 0; bState = 0; dblAt = -1; buildRoll = 0; buildNow.store(0);
                fillRoll = 0; shredArm = shredOn = false; shredNow.store(false);
                if (tapeOn) { rampBoth(halfNow ? 0.5f : 1.0f, 0.003f * fs); tapeOn = false; }
            }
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
                double tFrz = frzAt >= 0 ? frzAt : 1e18, tTri = triAt >= 0 ? triAt : 1e18, tDbl = dblAt >= 0 ? dblAt : 1e18;
                double t = std::min({tStep, tRoll, tEv, tFrz, tTri, tDbl});
                double dt = (t - pos) / per;   // samples until the next event
                if (std::ceil(dt - 1e-9) >= n - i) { render(i, n - i); pos += (n - i) * per; break; }
                int m = std::max(0, (int)std::ceil(dt - 1e-9));
                if (m > 0) { render(i, m); i += m; pos += m * per; }
                if (tDbl <= t) { dblAt = -1; dblHalf = true; onStep(dblK, 0.0); dblHalf = false; }   // DOUBLE: the 16th's second
                                          // break step
                else if (tFrz <= t) { if (!kbCut) bp->playAt(frzPos); frzAt += 0.5; }   // FREEZE: its 32nd again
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
            fxu[s].setGate(mix.kilLink == s + 1 ? ((mix.kilLinkMode == 0) == kilNow ? 0.0f : 1.0f) : 1.0f);   // KIL's LINK (held, whatever it mutes)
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
        if (mix.duckSpare == DS_RAISED) { int ro = bp->roleSounding(); spT = ro ? bmShare[ro - 1] : 0.0f; }   // (RAISED: its share)
        for (int i = 0; i < n; ++i) {
            if (spT > 0 || spareG > 0) { spareG += (spT - spareG) * spK; if (spareG < 1e-4f && spT == 0) spareG = 0; }
            float b = duckG + (1.0f - duckG) * spareG;
            duckG += (1.0f - duckG) * duckRel;
            gapG += ((bState == 3 ? 0.0f : 1.0f) - gapG) * gapK;   // the GAP: everything out over 3 ms, back as fast
            float gm = mg * gapG;
            float kL = bufK[(size_t)i] * kg * gm, kR = kRight[i] * kg * gm;
            float dL = dDL.run(bufDL[(size_t)i]) * dg * gm, dR = dDR.run(bufDR[(size_t)i]) * dg * gm;
            float bL = dBL.run(bufL[(size_t)i]) * bg * b * gm, bR = dBR.run(bufR[(size_t)i]) * bg * b * gm;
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
        sliceNow.store(bp->sliceSounding());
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
        if (e.kind == 4) { if (!kbCut && handSlice < 0 && rollRate() == 0 && !breakHeld() && bState != 3) { bp->play(e.slice, 0.0f, e.o); crossBreak(e.slice); } }
        else drumHit(e.kind, e.vel, e.open, e.pitch);
    }
    void drumHit(int d, float vel, bool open, float pitch) {
        if (d == 0) { if (!kkNow) { kick.trigger(vel, pitch); duckG = 1.0f - 0.9f * mix.duck; crossKick(); } }
        else if (d >= 1 && d <= 3 && !kdNow) {   // (KIL on DRUMS or ALL: no new hit, what rings rings on)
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
        else if (mix.crossOn == XO_BRKMIX && bmSnUp && bp->roleSounding() == 2) crossSnare();   // (raised as a snare: its
                                                                       // role as BREAK MIX takes it, ON KICK / ON 5+13 too)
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
        if (np >= 0) { patternNow.store(np); chooseKick(); chooseBreak(); }
        bp = &brk;
        dblAt = -1;
        // the pattern lines up with the host's bars: its start the last multiple of its length
        long k = (long)std::floor(p0);
        long M = pats[patternNow.load()].master();
        k0 = k - (((k % M) + M) % M);
        // the first step at or after p0; mid-step, the break comes in at its place in that step
        if (stepTime(k) < p0 - 1e-9) {
            double frac = (p0 - stepTime(k)) / std::max(1e-9, stepTime(k + 1) - stepTime(k));
            onStep(k, frac);
            dblHalf = false;             // (DOUBLE: a start in the 16th's second half played that step)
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
            if (np >= 0 && np != patternNow.load()) { patternNow.store(np); for (int& c : cyc) c = 0; chooseKick(); chooseBreak(); }
            k0 = k;
            ps = 0;
        }
        if (atStart && !dblHalf && bState && buildStep(k, ps)) ps = 0;   // (the drop: the pattern from its start)
        patStep.store((int)ps);
        const Pattern& P = pats[patternNow.load()];
        double t16 = stepTime(k), len16 = stepTime(k + 1) - t16;
        float stepLen = (float)(len16 / per);
        if (mix.breakTime == 3) {   // DOUBLE: the break's second step at the 16th's middle (a start past it: that one)
            if (dblHalf) { t16 += len16 * 0.5; frac = 0.0; }
            else if (frac >= 0.5) { dblHalf = true; frac = frac * 2.0 - 1.0; t16 += len16 * 0.5; }
            else { frac *= 2.0; dblAt = t16 + len16 * 0.5; dblK = k; }
        }
        if (seqMute.load()) return;   // MIDI ONLY: the notes play
        if (bState == 3) { stopBreak(); rollAt = -1; return; }   // the GAP: nothing
        if (atStart && !dblHalf) {
            static const int DL[4] = {L_KICK, L_SNARE, L_HAT, L_CLAP};
            for (int d = 0; d < 4; ++d) {
                if (bState == 2 && (mix.buildDrums == BD_NONE || (mix.buildDrums == BD_NO_KICK && d == 0))) continue;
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
        // BREAK TIME (the FM-1's): HALF the break a step every other 16th at half speed, its lane in its own 16ths; HALF
        // FAST the same speed but the lane at the tempo, one step in two heard. The drums keep the tempo.
        int bt = mix.breakTime;   // (DOUBLE, 3: two of its steps a 16th, the lane in its own: 2 x the 16th + the half)
        if ((bt == 1 || bt == 2) && (ps & 1)) return;
        long bps = bt == 1 ? ps / 2 : bt == 3 ? 2 * ps + (dblHalf ? 1 : 0) : ps;
        double bk = bt == 3 ? 0.5 : bt ? 2.0 : 1.0;
        double blen16 = len16 * bk;
        float bstepLen = stepLen * (float)bk;
        // SHRED: in the fill, STUTTER and DRILL roll, TAPE STOP winds down (no new slice), the others below
        int fz = bState ? -1 : shredZone(bps);
        fillRoll = fz >= 0 && (mix.shredMove == SH_STUTTER || mix.shredMove == SH_DRILL) ? (mix.shredMove == SH_STUTTER ? 3 : 4) : 0;
        if (mix.shredMove == SH_TAPE || tapeOn) {
            if (fz == 0) { rampBoth(0.0f, (float)(shredSteps(mix.shredLen) * (bt == 1 ? 2.0 : bt == 3 ? 0.5 : 1.0) / per)); tapeOn = true; }
            else if (fz < 0 && tapeOn) { rampBoth(halfNow ? 0.5f : 1.0f, 0.003f * fs); tapeOn = false; }
            if (fz > 0 && tapeOn) return;
        }
        // SPLIT: the break lane's even bars (2, 4) from break B when the pattern has one, with B's own Slice Map
        bool switched = false;
        if (rollRate() == 0 && !breakHeld()) {
            BreakPlayer* want = brkB.get() && ((bps % P.len[L_BREAK]) / 16) % 2 == 1 ? &brkB : &brk;
            if (want != bp) { bp->stop(); bp = want; switched = true; }
        }
        const Break* b = bp->get();
        int ns = b ? b->slices() : kMaxSteps;
        int loopSlice = (int)((bps % P.len[L_BREAK]) % ns);
        const Step* src = nullptr;
        int sl = -1;
        bool hold = false;
        static const int RL[3] = {L_BS, L_BK, L_BH};
        static const uint8_t RB[3] = {R_S, R_K, R_H};
        for (int j = 0; j < 3 && sl < 0; ++j) {
            const Step& s = P.at(RL[j], bps);
            if (s.v && chance(s)) { sl = pickSlice(P, RB[j], loopSlice, bps); if (sl >= 0) src = &s; }
        }
        if (sl < 0) {
            const Step& s = P.at(L_BREAK, bps);
            src = &s;
            if (s.v == BK_REST) sl = -2;
            else if (s.v == BK_HOLD || !chance(s)) hold = true;
            else sl = s.v == BK_LOOP ? loopSlice : (int)(s.v - BK_SLICE0) % ns;
        }
        const Step& fxs = P.at(L_BFX, bps);
        int fx = fxs.v && fxs.v < BFX_N && chance(fxs) ? (int)fxs.v : (int)BFX_NONE;
        if (rollRate() > 0) {
            if (rollAt < 0) {   // armed: it begins on this step, or waits (the break holding) for the next 8th or beat
                if ((mix.rollStart == RS_8TH && bps % 2) || (mix.rollStart == RS_BEAT && bps % 4)) return;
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
        if (hold && atStart) { if (fx) bp->fxNow(fx, bstepLen); return; }
        if (hold) sl = loopSlice;   // (coming in mid-step on a HOLD: the loop's own)
        int rat = std::max<int>(1, src->rat);
        bool chRev = false;
        if (!hold && !rndNow && b) {   // CHAOS: another slice of its role, turned round, rolled (the same every loop)
            ChaosParams cp;
            if (chaosNow(cp)) {
                int bl = std::max<int>(1, P.len[L_BREAK]);
                long loops = k >= 0 ? k / bl : -((-k + bl - 1) / bl);   // from the host's own position: the same in every playback
                chaosLoops.store(loops);
                ChaosHit h = chaosAt(cp, b->roles.data(), ns, sl, (int)(bps % bl), bl, chaosEpoch(cp, loops));
                sl = h.slice; chRev = h.rev;
                if (h.kind & CH_ROLL) rat = std::max(rat, h.rat);
            }
        }
        if (fz >= 0 && mix.shredMove == SH_REVERSE) {   // the fill's slices from its last back to its first, turned round
            int L = shredSteps(mix.shredLen), bl = std::max<int>(1, P.len[L_BREAK]);
            sl = (int)(((bps - fz + (L - 1 - fz)) % bl + bl) % bl) % ns;
            chRev = !chRev;
        }
        if (fz >= 0 && mix.shredMove == SH_RUSH) {   // a snare of the break each step, x2 then x3
            int sn = pickSlice(P, R_S, loopSlice, bps);
            if (sn >= 0) sl = sn;
            rat = std::max(rat, fz < shredSteps(mix.shredLen) / 2 ? 2 : 3);
        }
        PlayOpt o;
        o.pitch = (float)src->pitch + (fz >= 0 && mix.shredMove == SH_OCT ? 12.0f : 0.0f);
        o.rev = (((src->flags & SF_REV) != 0) != revNow) != chRev;   // REVERSE turns every slice round
        o.gain = std::min(1.27f, (float)src->vel / 100.0f);
        o.fx = fx;
        o.stepLen = bstepLen / (float)rat;
        int bmAct = bmxNow ? (int)BM_ALWAYS : mix.bmActive;
        if (bmAct == BM_ON_KICK) o.mixRoles = P.at(L_KICK, bps).v && !kkNow ? (uint8_t)7 : (uint8_t)0;
        else if (bmAct == BM_ON_5_13) o.mixRoles = (uint8_t)(R_K | R_H | ((bps % 16 == 4 || bps % 16 == 12) ? R_S : 0));
        bp->play(sl, (float)frac, o);
        if (atStart) crossBreak(sl);
        if (atStart)
            for (int j = 1; j < rat; ++j) addEv({t16 + blen16 * j / rat, 4, 0, sl, o, false, 0});
    }
    void rollHit() {
        int r = rollRate();
        if (r <= 0) { rollAt = -1; return; }
        if (!kbCut) bp->play(rollSlice);
        double len = r == 1 ? 2.0 : r == 2 ? 1.0 : r == 3 ? 0.5 : 0.25;   // (4: SHRED's DRILL, 1/64)
        if (mix.breakTime == 1) len *= 2.0;   // (BREAK TIME HALF: the break's own 16ths; HALF FAST the tempo's)
        if (mix.breakTime == 3) len *= 0.5;   // (DOUBLE: the break's own 16ths, half the tempo's)
        rollAt += len;
    }
    void render(int i, int m) {
        kick.render(bufK.data() + i, m);
        if (xbOn) for (int j = 0; j < m; ++j) bufK[(size_t)(i + j)] *= crossGain(absT + j);
        absT += m;
        for (Drum& d : drum) d.render(bufDL.data() + i, bufDR.data() + i, m);
        {   // the drums' DJ filter (the FM-1's DRUM FLT): as the break's, left a lowpass, right a highpass
            float f = mix.drumFilter;
            if (std::fabs(f) > 0.02f || std::fabs(dfltSm) > 0.02f) {
                for (int j = i; j < i + m; ++j) {
                    dfltSm += (f - dfltSm) * fltK;
                    if (((j - i) & 15) == 0) {
                        float a = std::fabs(dfltSm);
                        float hz = dfltSm < 0 ? 20000.0f * std::pow(0.005f, a) : 20.0f * std::pow(150.0f, a);
                        dflt.set(fs, hz, 0.8f); dfltR.set(fs, hz, 0.8f);
                    }
                    float lo, bp, hi, lo2, bp2, hi2;
                    dflt.run(bufDL[(size_t)j], lo, bp, hi); dfltR.run(bufDR[(size_t)j], lo2, bp2, hi2);
                    bufDL[(size_t)j] = dfltSm < 0 ? lo : hi; bufDR[(size_t)j] = dfltSm < 0 ? lo2 : hi2;
                }
            }
        }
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
        arp.run(bufL.data() + i, bufR.data() + i, m, arpOn, per, pos);
        for (int a = 0; a < AX_N; ++a) { arpSweep[a].store(arp.sweepOf(a)); arpAmt[a].store(arp.amtOf(a)); }
        // DUB: the break thrown into the echo (3/16) while held, its tail ringing on
        dub.run(bufL.data() + i, bufR.data() + i, m, dubNow ? 1.0f : 0.0f, (float)(3.0 / per));
    }
    // the black keys: what is on now, and what each press or release starts
    bool breakHeld() const { return halfNow || vnlNow || frzNow; }
    int rollRate() const { return std::max({rollNow, buildRoll, fillRoll}); }
    // where step ps is in a SHRED fill (0 its first step), or -1: a fill begins at its bar's last LENGTH steps, on the
    // bars EVERY gives or when the key asked
    int shredZone(long ps) {
        int L = shredSteps(mix.shredLen), in = (int)(ps % 16), from = 16 - L;
        if (in < from) { shredOn = false; shredNow.store(false); return -1; }
        if (in == from) {
            long bar = ps / 16;
            shredOn = shredArm || (mix.shredEvery > 0 && (bar + 1) % mix.shredEvery == 0);
            shredArm = false;
            shredNow.store(shredOn);
        }
        return shredOn ? in - from : -1;
    }
    // BUILD's step: begins on a bar, rolls 1/8 its first half, 1/16 the next quarter, 1/32 the last; the GAP; the DROP
    // (true: the pattern starts again here)
    bool buildStep(long k, long ps) {
        long len = 16L * std::max(1, mix.buildBars), gap = std::min<long>(buildGap16(mix.buildGap), len - 1);
        if (bState == 1) {
            if (ps % 16) return false;
            bState = 2; bStart = k;
        }
        long t = k - bStart;
        if (bState == 2 && t >= len - gap) { bState = 3; buildRoll = 0; arp.cut(AX_RISE); }
        if (bState == 2) {
            double pr = (double)t / (double)(len - gap);
            buildRoll = mix.buildStyle == BS_RISE ? 0 : pr < 0.5 ? 1 : pr < 0.75 ? 2 : 3;
            if (rollAt >= 0 && buildRoll != lastBuildRoll) rollAt = std::max(rollAt, (double)k);   // (a faster roll from this step)
            lastBuildRoll = buildRoll;
        }
        buildDone.store((float)std::min(1.0, (double)t / (double)len));
        if (t < len) return false;
        // the DROP
        bState = 0; buildRoll = 0; lastBuildRoll = 0;
        rollAt = -1;
        arp.cut(AX_RISE);
        int now = patternNow.load(), np = mix.buildAfter == 0 ? now : mix.buildAfter == 1 ? (now + 1) % kPatterns : std::min(kPatterns - 1, mix.buildAfter - 2);
        patternNow.store(np);
        for (int& c : cyc) c = 0;
        chooseKick();
        chooseBreak();
        bp = &brk;
        k0 = k;
        buildDone.store(0);
        return true;
    }
    void stopBreak() { brk.stop(); brkB.stop(); }
    void rampBoth(float m, float samples) { brk.rampSpeed(m, samples); brkB.rampSpeed(m, samples); }
    // the kick: the knobs', or the memory the pattern playing asks for (each block, and as a new pattern comes in)
    // the break: the pattern playing's own, else the selector's; SPLIT's B (each block, and as a pattern comes in)
    void chooseBreak() {
        int pn = patternNow.load();
        const Break* a = patA[pn].load();
        if (!a) a = wantBreak.load();
        if (a != brk.get()) brk.setBreak(a);
        const Break* b = patB[pn].load();
        if (b == a) b = nullptr;
        if (b != brkB.get()) { brkB.setBreak(b); if (!b) bp = &brk; }
    }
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
        kilNow = killKick.load() || has(PF_KIL);   // KIL held or latched; its MUTES say what goes
        kkNow = kilNow && mix.kilWhat != KW_DRUMS;
        kdNow = kilNow && mix.kilWhat != KW_KICKS;
        kbNow = killBreak.load() || has(PF_KBR);
        bool wasCut = kbCut;
        kbCut = kbNow && mix.kbrMode == KB_CUT;
        if (kbCut && !wasCut) stopBreak();   // CUT: out at the press
        revNow = has(PF_REV); gatNow = has(PF_GAT); dubNow = has(PF_DUB); rndNow = has(PF_RND); bmxNow = has(PF_BMX);
        x2Now = has(PF_X2); x4Now = has(PF_X4); chsNow = has(PF_CHS);
        arpOn = 0;
        for (int a = 0; a < AX_N; ++a) if (has(a < 6 ? PF_RISE + a : PF_CRUSH + (a - 6))) arpOn |= 1u << a;
        // BUILD: a press (or the window's) arms it, another calls it off before it starts
        if ((on & pfBit(PF_BLD)) || buildAsk.exchange(false)) {
            if (bState == 0 && running) bState = 1;
            else if (bState == 1) bState = 0;
        }
        if (bState == 2 && mix.buildStyle != BS_ROLLS) arpOn |= 1u << AX_RISE;
        if ((on & pfBit(PF_SHR)) || shredAsk.exchange(false)) shredArm = true;   // SHRED: a fill at this bar's end (or the next, past its start)
        arp.riseBars = bState == 2 ? std::max(0.25, (16.0 * mix.buildBars - buildGap16(mix.buildGap)) / 16.0) : 1.0;
        buildNow.store(bState);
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
    Svf flt, fltR, dflt, dfltR;
    Limiter lim;
    Delay<64> dDL, dDR, dBL, dBR;
    Delay<512> dStem[6];
    Rng rng;
    float fltSm = 0, dfltSm = 0, fltK = 0.001f, duckG = 1, duckRel = 0.0005f;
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
    float bmShare[3] = {0, 0, 0};   // BREAK MIX's kick, snare, hat as heard, dB / 12 from 0 to 1 (D SPARE RAISED)
    bool bmSnUp = false;            // BREAK MIX heard and its SNARE above 0 dB (CROSS on BRK MIX SNARE)
    bool kilNow = false, kkNow = false, kdNow = false, kbNow = false, revNow = false, gatNow = false, dubNow = false, rndNow = false, bmxNow = false;
    bool x2Now = false, x4Now = false, triNow = false, halfNow = false, vnlNow = false, frzNow = false;
    double frzAt = -1, frzPos = 0, triAt = -1, dblAt = -1;   // (dblAt: DOUBLE's half step, of 16th dblK)
    long dblK = 0;
    bool dblHalf = false;
    float gateG = 1, gateK = 0.01f;
    DubDelay dub;
    KickParams knobKick, kmem[kKickMems];
    bool kmemSet[kKickMems] = {};
    ArpBank arp;
    uint32_t arpOn = 0;
    int bState = 0, buildRoll = 0, lastBuildRoll = 0, fillRoll = 0;
    bool shredArm = false, shredOn = false, tapeOn = false;
    long bStart = 0;
    float gapG = 1.0f, gapK = 0.01f;
    bool xbOn = false;
    static constexpr int kEv = 96;
    Ev ev[kEv];
    int nEv = 0;
};

}  // namespace lbx
