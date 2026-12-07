// LOAF BREAKER X: the drums, synthesized in the spirit of a 909. SNARE two tuned bodies and a noise burst, HAT six
// square oscillators through a bandpass and a highpass (closed or open), CLAP noise bursts then a tail. Each a voice of
// its own; a new hit takes over the last with a 2 ms fade.
#pragma once
#include "Sample.h"

namespace lbx {

struct DrumParams {
    float level = 0.7f;   // 0..1
    float tune = 0.0f;    // semitones -12..12
    float decay = 0.5f;   // 0..1
    float tone = 0.5f;    // 0..1
    // the lab (the FM-1's SNARE / HAT / CLAP LABS, rethought): at these values the drum as it always was
    float snap = 0.0f;    // 0..1: a crack on the hit
    float shape = 0.5f;   // 0..1: SNARE its body's DROP, HAT its METAL (the oscillators spread), CLAP its bursts' SPREAD
    float layer = 0.0f;   // 0..1: SNARE a CLAP in it, HAT more NOISE, CLAP a BODY under it
    float gate = 0.0f;    // 0..1: cut after 20 - 400 ms (0: rings out)
};
inline const char* drumShapeName(int kind) { static const char* N[3] = {"DROP", "METAL", "SPREAD"}; return N[kind < 0 || kind > 2 ? 0 : kind]; }
inline const char* drumLayerName(int kind) { static const char* N[3] = {"CLAP", "NOISE", "BODY"}; return N[kind < 0 || kind > 2 ? 0 : kind]; }
inline float drumGateMs(float g) { return 20.0f + 380.0f * g; }

enum DrumKind { DK_SNARE, DK_HAT, DK_CLAP, DK_N };

class Drum {
public:
    explicit Drum(DrumKind k = DK_SNARE) : kind(k) {}
    void setKind(DrumKind k) { kind = k; }
    void prepare(float sampleRate) { fs = sampleRate; on = false; shot.prepare(fs); setParams(p); }
    // an imported sample plays instead of the synthesis (nullptr: the synthesis again)
    void setSample(const SampleData* s) { smp = s; }
    const SampleData* sample() const { return smp; }
    void setParams(const DrumParams& np) {
        p = np;
        shot.set(p.tune + pOff, openHat ? std::min(1.0f, p.decay + 0.35f) : p.decay, p.tone);
        float tm = semis(p.tune);
        if (kind == DK_SNARE) {
            nHp.highpass(fs, 1200.0f + 3000.0f * p.tone, 0.7f);
            nLp.lowpass(fs, 6000.0f + 8000.0f * p.tone, 0.7f);
        } else if (kind == DK_HAT) {
            nHp.highpass(fs, 6500.0f * tm, 0.9f);
            nBp.bandpass(fs, 9000.0f * tm, 1.2f + p.tone);
        } else {
            nBp.bandpass(fs, 1100.0f * tm, 1.4f + p.tone * 2.0f);
            nHp.highpass(fs, 500.0f, 0.7f);
        }
        snapHp.highpass(fs, 2500.0f, 0.7f);
        layBp.bandpass(fs, 1100.0f * tm, 2.0f);   // the snare's CLAP layer
        layHp.highpass(fs, 500.0f, 0.7f);
    }
    void trigger(float velocity = 1.0f, bool open = false, float pitchSemis = 0.0f) {
        pOff = pitchSemis;
        if (smp) { openHat = open; shot.set(p.tune + pOff, open ? std::min(1.0f, p.decay + 0.35f) : p.decay, p.tone); shot.trigger(smp, velocity * p.level); return; }
        carry = yLast; carryK = 1.0f;
        on = true; t = 0; vel = velocity; openHat = open;
        ph1 = ph2 = 0;
        for (float& x : hp) x = 0;
    }
    // adds into l, r
    void render(float* l, float* r, int n) {
        for (int i = 0; i < n; ++i) {
            float y = tick();
            l[i] += y; r[i] += y;
            if (shot.active()) shot.tick(l[i], r[i]);
        }
    }

private:
    static float blep(float t, float dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
    float tick() {
        float c = 0;
        if (carryK > 0) { c = carry * carryK; carryK -= 1.0f / (0.002f * fs); }
        if (!on) return yLast = c;
        float ts = t / fs;
        t += 1;
        float tm = semis(p.tune + pOff), y = 0;
        if (kind == DK_SNARE) {
            float d = 0.06f + 0.30f * p.decay;
            float f1 = 180.0f * tm * (1.0f + (p.shape == 0.5f ? 0.5f * std::exp(-ts / 0.004f) : 1.5f * p.shape * std::exp(-ts / (0.002f + 0.01f * p.shape)))), f2 = 330.0f * tm;
            ph1 += f1 / fs; ph1 -= std::floor(ph1);
            ph2 += f2 / fs; ph2 -= std::floor(ph2);
            float body = (std::sin(2 * kPi * ph1) * 0.7f + std::sin(2 * kPi * ph2) * 0.35f) * std::exp(-ts / (0.045f + 0.06f * p.decay));
            float n = nLp.run(nHp.run(rng.next())) * std::exp(-ts / (d * 0.5f));
            y = body * (1.0f - 0.5f * p.tone) + n * 1.4f;
            if (p.layer > 0) {   // a clap in it: three bursts 9 ms apart and a short tail, its own band
                float e = 0;
                for (int b = 0; b < 3; ++b) { float tb = ts - 0.009f * b; if (tb >= 0) e = std::max(e, std::exp(-tb / 0.0035f)); }
                if (ts > 0.018f) e = std::max(e, 0.7f * std::exp(-(ts - 0.018f) / 0.09f));
                y += p.layer * 3.0f * layHp.run(layBp.run(rng.next())) * e;
            }
            if (ts > d * 6 && (p.layer <= 0 || ts > 0.6f)) on = false;
        } else if (kind == DK_HAT) {
            static const float F[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
            float sq = 0;
            for (int k = 0; k < 6; ++k) {   // band-limited squares (PolyBLEP): no folding back
                float fk = p.shape == 0.5f ? F[k] : F[0] * std::pow(F[k] / F[0], 2.0f * p.shape);   // METAL: the spread
                float dt = fk * 1.4f * tm / fs;
                hp[k] += dt; hp[k] -= std::floor(hp[k]);
                float v = hp[k] < 0.5f ? 1.0f : -1.0f;
                v += blep(hp[k], dt);
                float h2 = hp[k] + 0.5f; h2 -= std::floor(h2);
                v -= blep(h2, dt);
                sq += v;
            }
            float d = openHat ? 0.15f + 0.5f * p.decay : 0.02f + 0.06f * p.decay;
            float mix = sq * 0.15f + rng.next() * (0.5f + 0.8f * p.layer);
            y = nHp.run(nBp.run(mix)) * 2.5f * std::exp(-ts / d);
            if (ts > d * 7) on = false;
        } else {
            // three bursts 10 ms apart, then the tail
            float e = 0;
            float sp = p.shape == 0.5f ? 0.010f : 0.002f + 0.016f * p.shape;   // SPREAD: the bursts' gap
            for (int b = 0; b < 3; ++b) {
                float tb = ts - sp * b;
                if (tb >= 0) e = std::max(e, std::exp(-tb / 0.004f));
            }
            float t0 = 2 * sp;
            float tail = ts > t0 ? std::exp(-(ts - t0) / (0.06f + 0.25f * p.decay)) : 0;
            e = std::max(e, tail * 0.8f);
            y = nHp.run(nBp.run(rng.next())) * 4.0f * e;
            if (p.layer > 0) {   // a BODY under it: a falling 200 Hz thump
                ph1 += 200.0f * tm * (1.0f + std::exp(-ts / 0.01f)) / fs; ph1 -= std::floor(ph1);
                y += p.layer * std::sin(2 * kPi * ph1) * std::exp(-ts / 0.05f);
            }
            if (ts > t0 + 0.01f && e < 0.0001f && (p.layer <= 0 || ts > 0.4f)) on = false;
        }
        if (p.snap > 0 && ts < 0.01f)   // SNAP: a crack, 2.5 kHz up, 0.8 ms
            y += p.snap * 2.5f * snapHp.run(rng.next()) * std::exp(-ts / 0.0008f);
        if (p.gate > 0) {   // GATE: cut after its time, over 3 ms
            float g0 = drumGateMs(p.gate) * 0.001f;
            if (ts > g0) { float gg = 1.0f - (ts - g0) / 0.003f; if (gg <= 0) { on = false; gg = 0; } y *= gg; }
        }
        return yLast = y * p.level * vel + c;
    }

    DrumKind kind;
    DrumParams p;
    float fs = 44100, t = 0, vel = 1, ph1 = 0, ph2 = 0, yLast = 0, carry = 0, carryK = 0;
    float hp[6] = {}, pOff = 0;
    bool on = false, openHat = false;
    Rng rng;
    Biquad nHp, nLp, nBp, snapHp, layBp, layHp;
    OneShot shot;
    const SampleData* smp = nullptr;
};

}  // namespace lbx
