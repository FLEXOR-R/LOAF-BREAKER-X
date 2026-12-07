// LOAF BREAKER X: the kick. A sine falling in pitch (the body and its sub), a click and a punch on top; the PRE EQ shapes
// what goes into the distortion, DRIVE and DISTO bend it, the SUB SPLIT keeps the lows under X FREQ clean. The whole
// voice runs at 4x the host's rate and comes down through a long FIR: the distortion's harmonics don't fold back.
#pragma once
#include "Dsp.h"

namespace lbx {

enum DistoType { DT_CLIP, DT_TANH, DT_FOLD, DT_RECT, DT_TUBE, DT_CRUSH, DT_N };

struct KickParams {
    float tune = 45.0f;      // Hz: where the pitch lands
    float drop = 36.0f;      // semitones above it at the hit
    float dropMs = 60.0f;    // how fast it falls
    float decayMs = 700.0f;  // the tail
    float click = 0.4f;      // 0..1
    float punch = 0.5f;      // 0..1
    float drive = 0.45f;     // 0..1: into the distortion
    float disto = 0.35f;     // 0..1: how hard it bends
    int type = DT_TANH;
    float tone = 0.6f;       // 0..1: the distortion's top (a lowpass)
    float xfreq = 0.0f;      // Hz: the SUB SPLIT, 0 off
    float eqLow = 0.0f, eqMid = 0.0f, eqHigh = 0.0f;   // dB, into the distortion
    float eqMidHz = 400.0f;
    float level = 0.8f;      // 0..1
};

class Kick {
public:
    void prepare(float sampleRate) {
        fs = sampleRate;
        hs = 4 * fs;
        dcK = 1.0f - 2 * kPi * 3.0f / fs;
        down.reset();
        on = false;
        setParams(p);
    }
    void setParams(const KickParams& np) {
        p = np;
        FPrev = F(xPrev);
        eqL.peak(hs, 90.0f, 0.7f, p.eqLow);
        eqM.peak(hs, p.eqMidHz, 1.2f, p.eqMid);
        eqH.peak(hs, 3000.0f, 0.7f, p.eqHigh);
        toneLp.lowpass(hs, 1500.0f * std::exp2(p.tone * 4.0f), 0.707f);
        if (p.xfreq > 0) {
            xLo1.lowpass(hs, p.xfreq, 0.707f); xLo2.lowpass(hs, p.xfreq, 0.707f);
        }
    }
    void trigger(float velocity = 1.0f) {
        on = true;
        t = 0;
        vel = velocity;
        // what was sounding fades out over 3 ms under the new hit: no click when a tail is cut
        carry = y4;
        carryK = 1.0f;
        ph = 0;
        clickN.s = 0x9e3779b9u;
    }
    bool active() const { return on || carryK > 0; }
    // adds the kick into out (mono), n samples
    void render(float* out, int n) {
        for (int i = 0; i < n; ++i) {
            float x4[4];
            for (int k = 0; k < 4; ++k) x4[k] = tick();
            float y = down.run(x4);
            float o = y - dcX + dcK * dcY;   // a DC blocker (~3 Hz): the asymmetric shapes leave an offset
            dcX = y; dcY = o;
            out[i] += o;
        }
    }

private:
    float tick() {   // one sample at 4x
        float c = 0;
        if (carryK > 0) {
            c = carry * carryK;
            carryK -= 1.0f / (0.003f * hs);
        }
        if (!on)
            return y4 = c;
        float ts = t / hs;
        t += 1.0f;
        float f = p.tune * semis(p.drop * std::exp(-ts * 1000.0f / std::max(p.dropMs, 1.0f)));
        ph += f / hs;
        if (ph >= 1) ph -= 1;
        float body = std::sin(2 * kPi * ph);
        // the amplitude: 2 ms up, then the tail's curve
        float tau = std::max(p.decayMs, 10.0f) * 0.001f * 0.35f;
        float amp = std::min(1.0f, ts / 0.0006f) * std::exp(-ts / tau);
        float punch = p.punch * std::sin(2 * kPi * ph * 2.0f) * std::exp(-ts / 0.025f);
        float click = 0;
        if (ts < 0.006f) {
            float n = clickN.next();
            click = p.click * (0.6f * n * std::exp(-ts / 0.0012f) + std::sin(2 * kPi * 2800.0f * ts) * std::exp(-ts / 0.002f));
        }
        float x = (body + punch) * amp + click;
        if (amp < 0.00002f && ts > 0.05f) on = false;   // (-94 dB: past the distortion still inaudible)
        // the SUB SPLIT: the lows under X FREQ go round the distortion
        float lows = 0;
        if (p.xfreq > 0) {
            lows = xLo2.run(xLo1.run(x));
            x -= lows;
        }
        x = eqH.run(eqM.run(eqL.run(x)));
        float g = 1.0f + p.drive * 14.0f;
        x *= g;
        x = shape(x);
        x = toneLp.run(x);
        return y4 = (x + lows) * p.level * vel + c;
    }
    // the shapes and their antiderivatives: the distortion is taken as (F(x) - F(x')) / (x - x') between two samples
    // (first-order antiderivative anti-aliasing), on top of the 4x: what it adds past Nyquist falls far faster
    static float logcosh(float y) { float a = std::fabs(y); return a + std::log1p(std::exp(-2.0f * a)) - 0.69314718f; }
    float f(float x) const {
        float d = p.disto;
        switch (p.type) {
        case DT_CLIP: { float c = 1.0f - 0.85f * d; return clampf(x, -c, c) / c * 0.8f; }
        case DT_TANH: { float a = 1.0f + 4.0f * d; return std::tanh(a * x) * 0.85f; }
        case DT_FOLD: { float v = 1.0f + 3.0f * d; return std::sin(v * x) * 0.85f; }
        case DT_RECT: { float th = std::tanh(x); return (th + d * (std::fabs(th) - 0.5f)) * 0.85f; }
        case DT_TUBE: { float a = 1.0f + 2.0f * d; return (x >= 0 ? std::tanh(x) : std::tanh(a * x) / a) * 0.85f; }
        case DT_CRUSH: { float q = crushQ(), v = clampf(x, -1.0f, 1.0f); return std::round(v * q) / q * 0.85f; }
        }
        return std::tanh(x);
    }
    float F(float x) const {
        float d = p.disto;
        switch (p.type) {
        case DT_CLIP: {
            float c = 1.0f - 0.85f * d, a = std::fabs(x);
            return 0.8f / c * (a <= c ? 0.5f * x * x : c * a - 0.5f * c * c);
        }
        case DT_TANH: { float a = 1.0f + 4.0f * d; return 0.85f / a * logcosh(a * x); }
        case DT_FOLD: { float v = 1.0f + 3.0f * d; return -0.85f / v * std::cos(v * x); }
        case DT_RECT: { float lc = logcosh(x); return 0.85f * (lc + d * ((x < 0 ? -lc : lc) - 0.5f * x)); }
        case DT_TUBE: { float a = 1.0f + 2.0f * d; return 0.85f * (x >= 0 ? logcosh(x) : logcosh(a * x) / (a * a)); }
        case DT_CRUSH: {
            // the staircase's integral: m the step, u = |x| q; past 1 the top step runs on
            float q = crushQ(), ax = std::fabs(x), over = 0;
            if (ax > 1.0f) { over = ax - 1.0f; ax = 1.0f; }
            float u = ax * q, m = std::round(u);
            return 0.85f * ((m * u - 0.5f * m * m) / (q * q) + over * std::round(q) / q);
        }
        }
        return logcosh(x);
    }
    float crushQ() const { return std::round(std::exp2(7.0f - 5.0f * p.disto)); }
    float shape(float x) {
        float dx = x - xPrev, y;
        float Fx = F(x);
        if (std::fabs(dx) > 1e-4f) y = (Fx - FPrev) / dx;
        else y = f(0.5f * (x + xPrev));
        xPrev = x; FPrev = Fx;
        return y;
    }

    KickParams p;
    float fs = 44100, hs = 176400;
    bool on = false;
    float t = 0, ph = 0, vel = 1, y4 = 0, carry = 0, carryK = 0, xPrev = 0, FPrev = 0, dcX = 0, dcY = 0, dcK = 0.9995f;
    Rng clickN;
    Biquad eqL, eqM, eqH, toneLp, xLo1, xLo2;
    Down4 down;
};

}  // namespace lbx
