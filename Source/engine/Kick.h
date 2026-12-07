// LOAF BREAKER X: the kick. A sine falling in pitch (the body and its sub), a click and a punch on top; the PRE EQ shapes
// what goes into the distortion, DRIVE and DISTO bend it, the SUB SPLIT keeps the lows under X FREQ clean. The whole
// voice runs at 4x the host's rate and comes down through a long FIR: the distortion's harmonics don't fold back.
#pragma once
#include "Sample.h"

namespace lbx {

enum DistoType { DT_CLIP, DT_TANH, DT_FOLD, DT_RECT, DT_TUBE, DT_CRUSH, DT_N };
// the tail from TAIL AT: as it comes (CLASSIC), a clean sine (CLEAN), the drive rising along it (DIRTY), cut short (CHOP)
enum TailMode { TM_CLASSIC, TM_CLEAN, TM_DIRTY, TM_CHOP, TM_N };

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
    float eqLow = 0.0f, eqMid = 0.0f, eqHigh = 0.0f;   // dB: the PRE EQ, three bells into the distortion
    float eqLowHz = 90.0f, eqMidHz = 400.0f, eqHighHz = 3000.0f;
    float eqLowQ = 0.7f, eqMidQ = 1.2f, eqHighQ = 0.7f;
    float postLow = 0.0f, postMid = 0.0f, postHigh = 0.0f;   // dB: the KICK EQ after it (a low shelf, a bell, a high shelf)
    float postLowHz = 80.0f, postMidHz = 1500.0f, postHighHz = 6000.0f, postMidQ = 1.0f;
    float attackMs = 0.6f;   // the rise at the hit
    int tailMode = 0;        // TM_*: what the tail does from TAIL AT
    float tailAtMs = 300.0f;
    float denvDepth = 0.0f;  // DRIVE ENV: -1..1, more drive at the hit (or less), coming back over denvMs
    float denvMs = 120.0f;
    float harm[4] = {0, 0, 0, 0};   // HARMONICS: the body's 2nd to 5th, -1..1 of it
    float clickHz = 2800.0f; // the click's tone
    float level = 0.8f;      // 0..1
    float body = 1.0f;       // 0..1: the synthesized kick (0: the sample alone)
    float smpLevel = 1.0f;   // 0..1: an imported kick, a layer into the PRE EQ and the distortion
    float smpTune = 0.0f;    // semitones
};

class Kick {
public:
    static constexpr int OS = 4;   // the voice's oversampling
    bool adaa = true;   // (tests: the shapes without it)
    void prepare(float sampleRate) {
        fs = sampleRate;
        hs = (float)OS * fs;
        dcK = 1.0f - 2 * kPi * 3.0f / fs;
        down.reset();
        on = false;
        setParams(p);
    }
    void setParams(const KickParams& np) {
        p = np;
        FPrev = F(xPrev);
        eqL.peak(hs, p.eqLowHz, p.eqLowQ, p.eqLow);
        eqM.peak(hs, p.eqMidHz, p.eqMidQ, p.eqMid);
        eqH.peak(hs, p.eqHighHz, p.eqHighQ, p.eqHigh);
        pqL.lowShelf(fs, p.postLowHz, p.postLow);
        pqM.peak(fs, p.postMidHz, p.postMidQ, p.postMid);
        pqH.highShelf(fs, p.postHighHz, p.postHigh);
        harmOn = std::fabs(p.harm[0]) + std::fabs(p.harm[1]) + std::fabs(p.harm[2]) + std::fabs(p.harm[3]) > 1e-5f;
        shaped = p.tailMode != TM_CLASSIC || std::fabs(p.denvDepth) > 1e-4f;
        {   // the clean tail comes in at the level the distorted one had there
            double ta = p.tailAtMs * 0.001, a = ampAt(p, ta), g = (1.0 + p.drive * 14.0) * driveAt(p, ta);
            double out = std::fabs(f(a * g)) / std::max(1e-6, a);
            cleanScale = std::clamp(out, 0.2, 4.0);
        }
        postOn = std::fabs(p.postLow) > 0.01f || std::fabs(p.postMid) > 0.01f || std::fabs(p.postHigh) > 0.01f;
        toneLp.lowpass(hs, 1500.0f * std::exp2(p.tone * 4.0f), 0.707f);
        if (p.xfreq > 0) {
            xLo1.lowpass(hs, p.xfreq, 0.707f); xLo2.lowpass(hs, p.xfreq, 0.707f);
        }
    }
    // the screen's curves: the pitch and the level over time, the PRE EQ and KICK EQ responses, the distortion's shape
    static double pitchAt(const KickParams& q, double t) { return q.tune * std::exp2(q.drop * std::exp(-t * 1000.0 / std::max(q.dropMs, 1.0f)) / 12.0); }
    static double ampAt(const KickParams& q, double t) {
        return std::min(1.0, t / std::max(0.0001, q.attackMs * 0.001)) * std::exp(-t / (std::max(q.decayMs, 10.0f) * 0.001 * 0.35));
    }
    // the drive's factor over time (DRIVE ENV, DIRTY), the clean tail's share (CLEAN), the level CHOP leaves
    static double driveAt(const KickParams& q, double t) {
        double g = 1.0;
        if (std::fabs(q.denvDepth) > 1e-4f) g *= std::max(0.05, 1.0 + q.denvDepth * 3.0 * std::exp(-t / (std::max(q.denvMs, 1.0f) * 0.001)));
        if (q.tailMode == TM_DIRTY) g *= 0.35 + 2.65 * std::min(1.0, t / std::max(0.01, q.tailAtMs * 0.001));
        return g;
    }
    static double cleanAt(const KickParams& q, double t) {
        if (q.tailMode != TM_CLEAN) return 0.0;
        double r = std::clamp((t - q.tailAtMs * 0.001) / 0.03, 0.0, 1.0);
        return r * r * (3 - 2 * r);
    }
    static double chopAt(const KickParams& q, double t) {
        if (q.tailMode != TM_CHOP) return 1.0;
        double r = (t - q.tailAtMs * 0.001) / 0.035;
        return r <= 0 ? 1.0 : r >= 1 ? 0.0 : (1 - r) * (1 - r);
    }
    double preEqDb(double f) const { return eqL.magDb(f, hs) + eqM.magDb(f, hs) + eqH.magDb(f, hs); }
    double postEqDb(double f) const { return pqL.magDb(f, fs) + pqM.magDb(f, fs) + pqH.magDb(f, fs); }
    double toneDb(double f) const { return toneLp.magDb(f, hs); }
    double transfer(double x) const { return f(x * (1.0 + p.drive * 14.0)); }   // what comes out for x going in
    const KickParams& params() const { return p; }
    void setSample(const SampleData* s) { smp = s; }
    const SampleData* sample() const { return smp; }
    void trigger(float velocity = 1.0f, float pitchSemis = 0.0f) {
        pm = std::exp2((double)pitchSemis / 12.0);
        spos = 0;
        sOn = smp != nullptr;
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
            float x4[OS];
            for (int k = 0; k < OS; ++k) x4[k] = tick();
            float y = down.run(x4);
            float o = y - dcX + dcK * dcY;   // a DC blocker (~3 Hz): the asymmetric shapes leave an offset
            dcX = y; dcY = o;
            if (postOn) o = pqH.run(pqM.run(pqL.run(o)));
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
        // everything before the distortion in double: a steep shape (FOLD's slope is ~50) turns the input's rounding
        // into noise, and how a float rounds can differ between processors (an AMD runner heard -46 dB, an Intel -90)
        double ts = (double)t / (double)hs;
        t += 1.0f;
        double f = (double)p.tune * pm * std::exp2((double)p.drop * std::exp(-ts * 1000.0 / std::max((double)p.dropMs, 1.0)) / 12.0);
        ph += f / (double)hs;
        if (ph >= 1) ph -= 1;
        double th0 = 6.283185307179586 * ph, body = std::sin(th0);
        if (harmOn) body += p.harm[0] * std::sin(2 * th0) + p.harm[1] * std::sin(3 * th0) + p.harm[2] * std::sin(4 * th0) + p.harm[3] * std::sin(5 * th0);
        // the amplitude: 0.6 ms up, then the tail's curve
        double tau = std::max((double)p.decayMs, 10.0) * 0.001 * 0.35;
        double amp = std::min(1.0, ts / std::max(0.0001, p.attackMs * 0.001)) * std::exp(-ts / tau);
        double punch = p.punch * std::sin(12.566370614359172 * ph) * std::exp(-ts / 0.025);
        double click = 0;
        if (ts < 0.006) {
            double n = clickN.next();
            click = p.click * (0.6 * n * std::exp(-ts / 0.0012) + std::sin(6.283185307179586 * p.clickHz * ts) * std::exp(-ts / 0.002));
        }
        double x = ((body + punch) * amp + click) * p.body;
        if (sOn) {   // the sample at 4x (linear: what it adds above the host's Nyquist the FIR takes out)
            float a, b;
            smp->at(spos, a, b);
            x += 0.5 * (double)(a + b) * p.smpLevel;
            spos += smp->rate / hs * semis(p.smpTune) * (float)pm;
            if (spos >= (float)smp->len() - 1) sOn = false;
        }
        if (amp < 0.00002 && ts > 0.05 && !sOn) on = false;   // (-94 dB: past the distortion still inaudible)
        // the SUB SPLIT: the lows under X FREQ go round the distortion
        double lows = 0;
        if (p.xfreq > 0) {
            lows = xLo2.run(xLo1.run(x));
            x -= lows;
        }
        x = eqH.run(eqM.run(eqL.run(x)));
        x *= (1.0 + p.drive * 14.0) * (shaped ? driveAt(p, ts) : 1.0);
        float y = toneLp.run(shape(x));
        if (shaped) {
            double w = cleanAt(p, ts);
            if (w > 0) y = (float)((1 - w) * y + w * std::sin(th0) * amp * cleanScale);   // the clean tail, its level met
            double ch = chopAt(p, ts);
            if (ch < 1) { y *= (float)ch; lows *= ch; if (ch <= 0 && !sOn) on = false; }
        }
        return y4 = (y + (float)lows) * p.level * vel + c;
    }
    // the shapes and their antiderivatives: the distortion is taken as (F(x) - F(x')) / (x - x') between two samples
    // (first-order antiderivative anti-aliasing), on top of the 4x: what it adds past Nyquist falls far faster. In
    // double: the difference of two close values divided by a small step would turn float's rounding (and each
    // machine's own maths library) into noise.
    static double logcosh(double y) { double a = std::fabs(y); return a + std::log1p(std::exp(-2.0 * a)) - 0.6931471805599453; }
    double f(double x) const {
        double d = p.disto;
        switch (p.type) {
        case DT_CLIP: { double c = 1.0 - 0.85 * d; return std::clamp(x, -c, c) / c * 0.8; }
        case DT_TANH: { double a = 1.0 + 4.0 * d; return std::tanh(a * x) * 0.85; }
        case DT_FOLD: { double v = 1.0 + 3.0 * d; return std::sin(v * x) * 0.85; }
        case DT_RECT: { double th = std::tanh(x); return (th + d * (std::fabs(th) - 0.5)) * 0.85; }
        case DT_TUBE: { double a = 1.0 + 2.0 * d; return (x >= 0 ? std::tanh(x) : std::tanh(a * x) / a) * 0.85; }
        case DT_CRUSH: {   // a staircase with rounded steps, u - sin(2 pi u) / 2 pi: flat on each level, smooth between
            double q = crushQ(), u = std::clamp(x, -1.0, 1.0) * q;
            return (u - std::sin(6.283185307179586 * u) / 6.283185307179586) / q * 0.85;
        }
        }
        return std::tanh(x);
    }
    double F(double x) const {
        double d = p.disto;
        switch (p.type) {
        case DT_CLIP: {
            double c = 1.0 - 0.85 * d, a = std::fabs(x);
            return 0.8 / c * (a <= c ? 0.5 * x * x : c * a - 0.5 * c * c);
        }
        case DT_TANH: { double a = 1.0 + 4.0 * d; return 0.85 / a * logcosh(a * x); }
        case DT_FOLD: { double v = 1.0 + 3.0 * d; return -0.85 / v * std::cos(v * x); }
        case DT_RECT: { double lc = logcosh(x); return 0.85 * (lc + d * ((x < 0 ? -lc : lc) - 0.5 * x)); }
        case DT_TUBE: { double a = 1.0 + 2.0 * d; return 0.85 * (x >= 0 ? logcosh(x) : logcosh(a * x) / (a * a)); }
        case DT_CRUSH: {
            // its integral: (u^2 / 2 + cos(2 pi u) / 4 pi^2) / q^2; past 1 the top level runs on
            double q = crushQ(), ax = std::fabs(x), over = 0;
            if (ax > 1.0) { over = ax - 1.0; ax = 1.0; }
            double u = ax * q, top = (q - std::sin(6.283185307179586 * q) / 6.283185307179586) / q;
            return 0.85 * ((0.5 * u * u + std::cos(6.283185307179586 * u) / 39.47841760435743) / (q * q) + over * top);
        }
        }
        return logcosh(x);
    }
    double crushQ() const { return std::round(std::exp2(7.0 - 5.0 * (double)p.disto)); }
    float shape(double x) {
        if (!adaa) return (float)f(x);
        double dx = x - xPrev, y;
        double Fx = F(x);
        if (std::fabs(dx) > 1e-6) y = (Fx - FPrev) / dx;
        else y = f(0.5 * (x + xPrev));
        xPrev = x; FPrev = Fx;
        return (float)y;
    }

    KickParams p;
    float fs = 44100, hs = 176400;
    bool on = false;
    float t = 0, vel = 1, y4 = 0, carry = 0, carryK = 0, dcX = 0, dcY = 0, dcK = 0.9995f;
    double xPrev = 0, FPrev = 0, ph = 0;
    Rng clickN;
    const SampleData* smp = nullptr;
    float spos = 0;
    double pm = 1;
    bool sOn = false;
    BiquadD eqL, eqM, eqH, xLo1, xLo2;
    Biquad toneLp, pqL, pqM, pqH;
    bool postOn = false, harmOn = false, shaped = false;
    double cleanScale = 1.0;
    Down<OS> down;
};

}  // namespace lbx
