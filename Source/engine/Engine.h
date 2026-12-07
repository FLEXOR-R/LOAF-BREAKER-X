// LOAF BREAKER X: the engine. A 32-step pattern (two bars, as long as a break) of five lanes, BREAK KICK SNARE HAT CLAP;
// the clock follows the host's position to the sample (ppq), or runs on its own tempo. Live: a slice played by hand,
// the rolls (1/8 1/16 1/32), KILL KICK, KILL BREAK, the break's DJ filter, the DUCK (the break dips under each kick).
// Everything a UI touches is an atomic or a plain byte the audio thread only reads.
#pragma once
#include "Breaks.h"
#include "Drums.h"
#include "Kick.h"
#include <array>
#include <atomic>

namespace lbx {

constexpr int kSteps = 32;
constexpr int kPatterns = 8;
constexpr int L_BREAK = 0, L_KICK = 1, L_SNARE = 2, L_HAT = 3, L_CLAP = 4, L_N = 5;

// the BREAK lane: what a step plays
constexpr uint8_t BK_LOOP = 0;     // the loop's own slice at that step (the break as recorded)
constexpr uint8_t BK_SLICE0 = 1;   // 1..32: slice n - 1
constexpr uint8_t BK_HOLD = 40;    // nothing new: what plays rings on
constexpr uint8_t BK_REST = 41;    // silence
// the drum lanes: 0 off, 1 on, 2 accent; the HAT 1 closed, 2 open, 3 closed accented

struct Pattern {
    std::array<std::array<std::atomic<uint8_t>, kSteps>, L_N> s;
    Pattern() { clear(); }
    void clear() { for (auto& l : s) for (auto& c : l) c.store(0, std::memory_order_relaxed); }
    uint8_t get(int lane, int step) const { return s[(size_t)lane][(size_t)step].load(std::memory_order_relaxed); }
    void set(int lane, int step, uint8_t v) { s[(size_t)lane][(size_t)step].store(v, std::memory_order_relaxed); }
    void copyFrom(const Pattern& o) { for (int l = 0; l < L_N; ++l) for (int k = 0; k < kSteps; ++k) set(l, k, o.get(l, k)); }
};

struct Transport {
    bool hostPlaying = false;   // the host says it plays and gives a position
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
};

class Engine {
public:
    // set by the UI thread
    std::atomic<int> heldSlice{-1};     // a slice played by hand, -1 none
    std::atomic<int> roll{0};           // 0 off, 1 1/8, 2 1/16, 3 1/32
    std::atomic<bool> killKick{false}, killBreak{false};
    std::atomic<bool> internalPlay{false};
    std::atomic<int> nextPattern{-1};   // asked: in at the pattern's start (or at once when stopped)
    std::atomic<int> audition{-1};      // a drum heard once: 0 kick, 1 snare, 2 hat, 3 clap
    // read by the UI thread
    std::atomic<int> stepNow{-1}, patternNow{0};
    std::atomic<float> brkPos{-1}, peakL{0}, peakR{0}, tempoNow{170};

    Pattern patterns[kPatterns];

    void prepare(float sampleRate, int maxBlock) {
        fs = sampleRate;
        kick.prepare(fs);
        for (int d = 0; d < 3; ++d) { drum[d].setKind((DrumKind)d); drum[d].prepare(fs); }
        brk.prepare(fs);
        bufK.assign((size_t)maxBlock, 0); bufD.assign((size_t)maxBlock, 0);
        bufL.assign((size_t)maxBlock, 0); bufR.assign((size_t)maxBlock, 0);
        flt.reset(); fltR.reset();
        duckRel = 1.0f - std::exp(-1.0f / (0.07f * fs));
        fltK = 1.0f - std::exp(-1.0f / (0.015f * fs));
        running = false;
    }
    void setBreak(const Break* b) { brk.setBreak(b); }
    void setKick(const KickParams& p) { kick.setParams(p); }
    void setDrum(int d, const DrumParams& p) { drum[d].setParams(p); }
    void setMix(const MixParams& m) { mix = m; }
    // a hit now, from the audio thread (MIDI): 0 kick, 1 snare, 2 hat, 3 clap
    void hit(int d, float vel, bool open = false) {
        if (d == 0) { if (!killKick.load()) { kick.trigger(vel); duckG = 1.0f - 0.9f * mix.duck; } }
        else if (d >= 1 && d <= 3) drum[d - 1].trigger(vel, open);
    }

    // renders n samples into l, r (overwritten)
    void process(float* l, float* r, int n, const Transport& tr) {
        if (n > (int)bufK.size()) { bufK.resize((size_t)n); bufD.resize((size_t)n); bufL.resize((size_t)n); bufR.resize((size_t)n); }
        std::fill(bufK.begin(), bufK.begin() + n, 0.0f); std::fill(bufD.begin(), bufD.begin() + n, 0.0f);
        std::fill(bufL.begin(), bufL.begin() + n, 0.0f); std::fill(bufR.begin(), bufR.begin() + n, 0.0f);

        double bpm = tr.hostPlaying && tr.bpm > 20 ? tr.bpm : (double)mix.tempo;
        tempoNow.store((float)bpm);
        brk.setSpeed((float)bpm, mix.brkPitch);
        double per = bpm / 60.0 * 4.0 / fs;   // 16ths a sample
        bool play = tr.hostPlaying || internalPlay.load();

        int a = audition.exchange(-1);
        if (a == 0) kick.trigger(0.9f); else if (a > 0) drum[a - 1].trigger(0.9f, false);
        // a slice played by hand comes in at once; let go, the pattern takes over at its next step (stopped: silence)
        int held = heldSlice.load();
        if (held >= 0 && held != handSlice) { brk.play(held); handSlice = held; }
        if (held < 0 && handSlice >= 0) { handSlice = -1; if (!running) brk.stop(); }

        if (!play) {
            if (running) { brk.stop(); running = false; stepNow.store(-1); }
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
                double tStep = stepTime(nextStep), tRoll = rollAt >= 0 ? rollAt : 1e18;
                double dt = (std::min(tStep, tRoll) - pos) / per;   // samples until the next event
                if (std::ceil(dt - 1e-9) >= n - i) { render(i, n - i); pos += (n - i) * per; break; }
                int m = std::max(0, (int)std::ceil(dt - 1e-9));
                if (m > 0) { render(i, m); i += m; pos += m * per; }
                if (tRoll <= tStep) rollHit(); else { onStep(nextStep, 0.0); ++nextStep; }
            }
        }
        // the mix
        float pl = 0, pr = 0;
        float kg = mix.kick, dg = mix.drums, bg = mix.brk, mg = mix.master;
        for (int i = 0; i < n; ++i) {
            float b = duckG;
            duckG += (1.0f - duckG) * duckRel;
            float L = bufK[(size_t)i] * kg + bufD[(size_t)i] * dg + bufL[(size_t)i] * bg * b;
            float R = bufK[(size_t)i] * kg + bufD[(size_t)i] * dg + bufR[(size_t)i] * bg * b;
            L = softLimit(L * mg); R = softLimit(R * mg);
            l[i] = L; r[i] = R;
            pl = std::max(pl, std::fabs(L)); pr = std::max(pr, std::fabs(R));
        }
        peakL.store(std::max(pl, peakL.load() * 0.9f)); peakR.store(std::max(pr, peakR.load() * 0.9f));
        brkPos.store(brk.position());
    }

private:
    double stepTime(long k) const { return (double)k + ((k & 1) ? mix.swing / 3.0 : 0.0); }
    void start(double p0) {
        running = true;
        int np = nextPattern.exchange(-1);
        if (np >= 0) patternNow.store(np);
        // the first step at or after p0; mid-step, the break comes in at its place in that step
        long k = (long)std::floor(p0);
        if (stepTime(k) < p0 - 1e-9) {
            double frac = (p0 - stepTime(k)) / std::max(1e-9, stepTime(k + 1) - stepTime(k));
            onStep(k, frac);
            nextStep = k + 1;
        } else nextStep = k;
        rollAt = -1;
    }
    void onStep(long k, double frac) {
        bool atStart = frac <= 0.0;
        int s = (int)(((k % kSteps) + kSteps) % kSteps);
        if (s == 0) { int np = nextPattern.exchange(-1); if (np >= 0) patternNow.store(np); }
        stepNow.store(s);
        const Pattern& P = patterns[patternNow.load()];
        if (atStart) {
            uint8_t kv = P.get(L_KICK, s);
            if (kv && !killKick.load()) { kick.trigger(kv == 2 ? 1.0f : 0.8f); duckG = 1.0f - 0.9f * mix.duck; }
            uint8_t sv = P.get(L_SNARE, s); if (sv) drum[0].trigger(sv == 2 ? 1.0f : 0.8f, false);
            uint8_t hv = P.get(L_HAT, s); if (hv) drum[1].trigger(hv == 3 ? 1.0f : 0.75f, hv == 2);
            uint8_t cv = P.get(L_CLAP, s); if (cv) drum[2].trigger(cv == 2 ? 1.0f : 0.8f, false);
        }
        // the break: a slice by hand holds; KILL BREAK silences it; a roll repeats the step's slice
        if (handSlice >= 0) return;
        uint8_t bv = P.get(L_BREAK, s);
        int sl = bv == BK_LOOP ? s : bv >= BK_SLICE0 && bv < BK_SLICE0 + kSteps ? bv - BK_SLICE0 : -1;
        if (roll.load() > 0) {
            if (rollAt < 0) {
                rollSlice = sl >= 0 ? sl : brk.sliceSounding() >= 0 ? brk.sliceSounding() : s;
                rollAt = stepTime(k);
            }
            return;   // rollHit plays it
        }
        rollAt = -1;
        if (killBreak.load() || bv == BK_REST) { brk.stop(); return; }
        if (bv == BK_HOLD && atStart) return;
        brk.play(sl >= 0 ? sl : s, (float)frac);
    }
    void rollHit() {
        int r = roll.load();
        if (r <= 0) { rollAt = -1; return; }
        if (!killBreak.load()) brk.play(rollSlice);
        double len = r == 1 ? 2.0 : r == 2 ? 1.0 : 0.5;
        rollAt += len;
    }
    void render(int i, int m) {
        kick.render(bufK.data() + i, m);
        for (Drum& d : drum) d.render(bufD.data() + i, m);
        brk.render(bufL.data() + i, bufR.data() + i, m, 1.0f);
        // the DJ filter: left a lowpass from 20 kHz down, right a highpass from 20 Hz up
        float f = mix.brkFilter;
        if (std::fabs(f) > 0.02f || std::fabs(fltSm) > 0.02f) {
            for (int j = i; j < i + m; ++j) {
                fltSm += (f - fltSm) * fltK;
                if (((j - i) & 15) == 0) {
                    float a = std::fabs(fltSm);
                    float hz = fltSm < 0 ? 20000.0f * std::pow(0.005f, a) : 20.0f * std::pow(150.0f, a);
                    flt.set(fs, hz, 0.85f); fltR.set(fs, hz, 0.85f);
                }
                float lo, bp, hi, lo2, bp2, hi2;
                flt.run(bufL[(size_t)j], lo, bp, hi); fltR.run(bufR[(size_t)j], lo2, bp2, hi2);
                bufL[(size_t)j] = fltSm < 0 ? lo : hi; bufR[(size_t)j] = fltSm < 0 ? lo2 : hi2;
            }
        }
    }

    float fs = 44100;
    Kick kick;
    Drum drum[3];
    BreakPlayer brk;
    MixParams mix;
    std::vector<float> bufK, bufD, bufL, bufR;
    Svf flt, fltR;
    float fltSm = 0, fltK = 0.001f, duckG = 1, duckRel = 0.0005f;
    bool running = false;
    double pos = 0, rollAt = -1;
    long nextStep = 0;
    int rollSlice = 0, handSlice = -1;
};

}  // namespace lbx
