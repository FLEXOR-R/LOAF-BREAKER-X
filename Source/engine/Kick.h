// LOAF BREAKER X: the kick. A sine falling in pitch (the body and its sub), a click and a punch on top; the PRE EQ shapes
// what goes into the distortion, DRIVE and DISTO bend it, the SUB SPLIT keeps the lows under X FREQ clean. The whole
// voice runs at 8x the host's rate and comes down through a long FIR: the distortion's harmonics don't fold back.
#pragma once
#include "Sample.h"
#include "Wavetable.h"

namespace lbx {

enum DistoType { DT_CLIP, DT_TANH, DT_FOLD, DT_RECT, DT_TUBE, DT_CRUSH, DT_N };
// the tail from TAIL AT: as it comes (CLASSIC), a clean sine (CLEAN), the drive rising along it (DIRTY), cut short (CHOP)
enum TailMode { TM_CLASSIC, TM_CLEAN, TM_DIRTY, TM_CHOP, TM_N };
// WRECK (the FM-1's, rethought for no aliasing): an octave up (OCT: the wave squared), a ring at a ratio of the kick's
// own pitch (RING), an octave down (SUB: a sine at half its phase), a diode's lopsided clip, tape's soft one, a biased
// tanh; after the distortion and SCREAM, before the clean tail and the SUB SPLIT's lows
enum WreckType { WR_OFF, WR_OCT, WR_RING, WR_SUB, WR_DIODE, WR_TAPE, WR_BIAS, WR_N };
inline const char* wreckName(int i) {
    static const char* N[WR_N] = {"OFF", "OCT", "RING", "SUB", "DIODE", "TAPE", "BIAS"};
    return N[i < 0 || i >= WR_N ? 0 : i];
}

// first-order antiderivative anti-aliasing of a shape f with its integral F, in double: (F(x) - F(x')) / (x - x')
struct Adaa1 {
    double xp = 0, Fp = 0;
    bool first = true;
    template <class Ff, class FF> double run(double x, Ff f, FF F) {
        double Fx = F(x);
        if (first) { first = false; xp = x; Fp = Fx; return f(x); }
        double dx = x - xp, y = std::fabs(dx) > 1e-6 ? (Fx - Fp) / dx : f(0.5 * (x + xp));
        xp = x; Fp = Fx;
        return y;
    }
};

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
    float scream = 0.0f;     // 0..1: SCREAM, a second, harder stage after the distortion
    int wreck = WR_OFF;      // WRECK: WR_*
    float wrAmt = 0.5f, wrTone = 0.5f, wrMix = 1.0f;   // how hard; its top (RING: the ratio, 1x-8x the pitch); dry / wet
    float mbLow = 0.0f, mbMid = 0.0f, mbHigh = 0.0f;   // MB DRIVE: each band driven, 0..1
    float mbSplit = 150.0f;  // Hz: LOW under it, MID to 5x it, HIGH above
    // the layers (the FM-1's GRIT and SYNTH), into the PRE EQ and the distortion with the body: GRIT a band of noise, SYNTH
    // a saw (or square: SHAPE) on the kick's own pitch, an octave under, on it or over (OCT -1..1), each its own decay
    float grit = 0.0f, gritMs = 60.0f, gritHz = 1200.0f;
    float synth = 0.0f, synthMs = 250.0f, synthTone = 0.5f, synthShape = 0.0f;
    int synthOct = 0;
    // the WAVETABLE (the FM-1's KICK › DIST › WT): 0 off (TYPE's shape), 1..4 CLASSIC FAT FOLD DIGITAL in its place;
    // POSITION 0..8 a curve (between two: both blended), SCAN the place at the hit, +-curves, back as the pitch falls
    int wtTable = 0;
    float wtPos = 0.0f, wtScan = 0.0f;
};

class Kick {
public:
    static constexpr int OS = 8;   // the voice's oversampling
    bool adaa = true;   // (tests: the shapes without it)
    void prepare(float sampleRate) {
        fs = sampleRate;
        hs = (float)OS * fs;
        dcK = 1.0f - 2 * kPi * 3.0f / fs;
        down.reset();
        WtBank::get();   // the wavetable's integrals, built once (~40 ms): here, never on the audio thread
        on = false;
        setParams(p);
    }
    void setParams(const KickParams& np) {
        p = np;
        wpos = wtPlace(p, 0.0);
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
        gritOn = p.grit > 1e-4f;
        if (gritOn) gritBp.bandpass(hs, std::clamp(p.gritHz, 100.0f, 12000.0f), 1.0);
        synOn = p.synth > 1e-4f;
        if (synOn) {   // 300 Hz - 18 kHz, 24 dB an octave: what it has above the ear (a saw's endless harmonics) would fold back
            double fc = std::min(18000.0, 300.0 * std::exp2(p.synthTone * 6.0));   // in the distortion
            synLp.lowpass(hs, fc, 0.5412); synLp2.lowpass(hs, fc, 1.3066);
        }
        scrOn = p.scream > 1e-4f;
        wrOn = p.wreck > WR_OFF && p.wreck < WR_N && p.wrMix > 1e-4f;
        if (wrOn) {
            wrLp.lowpass(hs, 1200.0f * std::exp2(p.wrTone * 4.0f), 0.707f);
            wrHp.highpass(hs, 30.0f, 0.707f);
        }
        mbOn = p.mbLow > 1e-4f || p.mbMid > 1e-4f || p.mbHigh > 1e-4f;
        if (mbOn) {
            float sp = std::clamp(p.mbSplit, 40.0f, 800.0f);
            mbL1.lowpass(hs, sp, 0.707f); mbL2.lowpass(hs, sp, 0.707f);
            mbM1.lowpass(hs, sp * 5.0f, 0.707f); mbM2.lowpass(hs, sp * 5.0f, 0.707f);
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
    // the wavetable's place t seconds after the hit (SCAN's share falls as the pitch does)
    static double wtPlace(const KickParams& q, double t) {
        double e = std::exp(-t * 1000.0 / std::max(q.dropMs, 1.0f));
        return std::clamp((double)q.wtPos + (double)q.wtScan * e, 0.0, (double)(WT_CURVES - 1));
    }
    double wtShown() const { return wpos; }   // the place transfer() draws
    // the curve at place pl, what transfer() would give there (the window's picture of the hit, SCAN's)
    double transferAt(double x, double pl) const {
        double keep = wpos; wpos = std::clamp(pl, 0.0, (double)(WT_CURVES - 1));
        double y = f(x * (1.0 + p.drive * 14.0));
        wpos = keep;
        return y;
    }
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
        synPh = 0;
        gritN.s = 0x2545f491u;
        subPh = 0;
        ringPh = 0;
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
    float tick() {   // one sample at 8x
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
        if (wrOn) {   // WRECK's own phases: half the kick's (SUB), a ratio of it (RING)
            subPh += 0.5 * f / (double)hs; if (subPh >= 1) subPh -= 1;
            ringPh += f * std::exp2(3.0 * (double)p.wrTone) / (double)hs; ringPh -= std::floor(ringPh);
        }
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
        double layEnv = 0;   // (the layers' own tails keep the voice on)
        if (gritOn) {
            double ge = std::exp(-ts / (std::max(5.0f, p.gritMs) * 0.001));
            x += p.grit * 1.5 * gritBp.run((double)gritN.next()) * ge * std::min(1.0, ts / 0.0005);
            layEnv = std::max(layEnv, ge * p.grit);
        }
        if (synOn) {   // band-limited (PolyBLEP) at 8x, then its own lowpass
            double fq = f * std::exp2((double)std::clamp(p.synthOct, -1, 1)), dt = fq / (double)hs;
            synPh += dt; if (synPh >= 1) synPh -= 1;
            double saw = 2.0 * synPh - 1.0 - blep(synPh, dt);
            double sq = (synPh < 0.5 ? 1.0 : -1.0) + blep(synPh, dt) - blep(std::fmod(synPh + 0.5, 1.0), dt);
            double w = (1.0 - p.synthShape) * saw + p.synthShape * sq;
            double se = std::exp(-ts / (std::max(10.0f, p.synthMs) * 0.001));
            x += p.synth * 0.6 * synLp2.run(synLp.run(w)) * se * std::min(1.0, ts / 0.0006);
            layEnv = std::max(layEnv, se * p.synth);
        }
        if (sOn) {   // the sample at 8x (linear: what it adds above the host's Nyquist the FIR takes out)
            float a, b;
            smp->at(spos, a, b);
            x += 0.5 * (double)(a + b) * p.smpLevel;
            spos += smp->rate / hs * semis(p.smpTune) * (float)pm;
            if (spos >= (float)smp->len() - 1) sOn = false;
        }
        if (amp < 0.00002 && layEnv < 0.00002 && ts > 0.05 && !sOn) on = false;   // (-94 dB: past the distortion still inaudible)
        // the SUB SPLIT: the lows under X FREQ go round the distortion
        double lows = 0;
        if (p.xfreq > 0) {
            lows = xLo2.run(xLo1.run(x));
            x -= lows;
        }
        x = eqH.run(eqM.run(eqL.run(x)));
        x *= (1.0 + p.drive * 14.0) * (shaped ? driveAt(p, ts) : 1.0);
        if (p.wtTable > 0 && p.wtScan != 0.0f) {   // the place moves: F at the last input taken again at the new place
            wpos = wtPlace(p, ts);
            FPrev = F(xPrev);
        }
        float y = toneLp.run(shape(x));
        if (scrOn) y = (float)scream(y);
        if (wrOn) y = (float)wreckRun(y, amp);
        if (shaped) {
            double w = cleanAt(p, ts);
            if (w > 0) y = (float)((1 - w) * y + w * std::sin(th0) * amp * cleanScale);   // the clean tail, its level met
            double ch = chopAt(p, ts);
            if (ch < 1) { y *= (float)ch; lows *= ch; if (ch <= 0 && !sOn) on = false; }
        }
        double out = (double)y + lows;
        if (mbOn) out = mbDrive(out);
        return y4 = (float)out * p.level * vel + c;
    }
    // SCREAM: tanh driven up to 9x, cross-faded in over its first third (0: as before)
    double scream(double y) {
        double g = 1.0 + 8.0 * p.scream, m = std::min(1.0, 3.0 * (double)p.scream);
        double w = 0.9 * scrA.run(y * g, [](double v) { return std::tanh(v); }, [](double v) { return logcosh(v); });
        return y + m * (w - y);
    }
    double wreckRun(double y, double amp) {
        double a = p.wrAmt, w = y;
        switch (p.wreck) {
        case WR_OCT: {   // the octave up: y^2 (a square's band is twice the wave's, under 8x's Nyquist: nothing folds back),
            double y2 = y * y;   // y^4 with AMOUNT (the octave over it); the offset they carry taken off by a 30 Hz highpass
            w = wrLp.run(wrHp.run(1.5 * ((1.0 - a) * y2 + a * 2.0 * y2 * y2)));
            break;
        }
        case WR_RING: w = y * (1.0 - a + a * std::sin(6.283185307179586 * ringPh)); break;
        case WR_SUB: w = wrLp.run(y + 1.2 * a * std::sin(6.283185307179586 * subPh) * amp); break;
        case WR_DIODE: {   // one side clips soft and late, the other early: 1 - e^-x, -k (1 - e^(x / k))
            double g = 1.0 + 7.0 * a;
            constexpr double k = 0.35;
            w = wrLp.run(0.9 * wrA.run(y * g,
                [](double v) { return v >= 0 ? 1.0 - std::exp(-v) : -k * (1.0 - std::exp(v / k)); },
                [](double v) { return v >= 0 ? v + std::exp(-v) - 1.0 : -k * v + k * k * (std::exp(v / k) - 1.0); }));
            break;
        }
        case WR_TAPE: {   // x / (1 + |x|), its top darker
            double g = 1.0 + 5.0 * a;
            w = wrLp.run(1.1 * wrA.run(y * g, [](double v) { return v / (1.0 + std::fabs(v)); },
                                       [](double v) { double u = std::fabs(v); return u - std::log1p(u); }));
            break;
        }
        case WR_BIAS: {   // tanh(x + b) - tanh(b): lopsided, even harmonics
            double g = 1.0 + 5.0 * a, b = 0.15 + 0.85 * a, tb = std::tanh(b);
            w = wrLp.run(0.9 * wrA.run(y * g, [b, tb](double v) { return std::tanh(v + b) - tb; },
                                       [b, tb](double v) { return logcosh(v + b) - logcosh(b) - tb * v; }));
            break;
        }
        }
        return y + (double)p.wrMix * (w - y);
    }
    // MB DRIVE: LOW under SPLIT, MID to 5x it, HIGH above (each the rest minus what is under: they sum back exactly), each
    // band tanh driven up to 10x, cross-faded in over its first quarter (0: the band untouched)
    double mbDrive(double s) {
        double lo = mbL2.run(mbL1.run(s)), r = s - lo, mid = mbM2.run(mbM1.run(r)), hi = r - mid;
        auto band = [](double x, double d, Adaa1& st) {
            if (d <= 1e-4) return x;
            double g = 1.0 + 9.0 * d, m = std::min(1.0, 4.0 * d);
            double w = st.run(x * g, [](double v) { return std::tanh(v); }, [](double v) { return logcosh(v); }) / g * (1.0 + 2.0 * d);
            return x + m * (w - x);
        };
        return band(lo, p.mbLow, mbA[0]) + band(mid, p.mbMid, mbA[1]) + band(hi, p.mbHigh, mbA[2]);
    }
    // the shapes and their antiderivatives: the distortion is taken as (F(x) - F(x')) / (x - x') between two samples
    // (first-order antiderivative anti-aliasing), on top of the 8x: what it adds past Nyquist falls far faster. In
    // double: the difference of two close values divided by a small step would turn float's rounding (and each
    // machine's own maths library) into noise.
    static double blep(double t, double dt) {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }
    static double logcosh(double y) { double a = std::fabs(y); return a + std::log1p(std::exp(-2.0 * a)) - 0.6931471805599453; }
    // the wavetable: h = x (1 + 3 DISTO) WT_IN, two neighbouring curves blended by the place
    static constexpr double WT_IN = 0.15;
    double wtA() const { return (1.0 + 3.0 * (double)p.disto) * WT_IN; }
    double wf(double x) const {
        const WtBank& b = WtBank::get();
        int t = std::clamp(p.wtTable - 1, 0, WT_TABLES - 1), i = std::min((int)wpos, WT_CURVES - 2);
        double w = wpos - i, h = x * wtA();
        int k = t * WT_CURVES + i;
        return 0.85 * ((1.0 - w) * b.f(k, h) + (w > 0 ? w * b.f(k + 1, h) : 0.0));
    }
    double wF(double x) const {
        const WtBank& b = WtBank::get();
        int t = std::clamp(p.wtTable - 1, 0, WT_TABLES - 1), i = std::min((int)wpos, WT_CURVES - 2);
        double w = wpos - i, a = wtA(), h = x * a;
        int k = t * WT_CURVES + i;
        return 0.85 / a * ((1.0 - w) * b.F(k, h) + (w > 0 ? w * b.F(k + 1, h) : 0.0));
    }
    double f(double x) const {
        double d = p.disto;
        if (p.wtTable > 0) return wf(x);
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
        if (p.wtTable > 0) return wF(x);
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
    mutable double wpos = 0;   // the wavetable's place now (transferAt moves it for a moment)
    Rng clickN;
    const SampleData* smp = nullptr;
    float spos = 0;
    double pm = 1;
    bool sOn = false;
    BiquadD eqL, eqM, eqH, xLo1, xLo2;
    Biquad toneLp, pqL, pqM, pqH;
    bool postOn = false, harmOn = false, shaped = false, scrOn = false, wrOn = false, mbOn = false, gritOn = false, synOn = false;
    double synPh = 0;
    Rng gritN;
    BiquadD gritBp, synLp, synLp2;
    double subPh = 0, ringPh = 0;
    Adaa1 scrA, wrA, mbA[3];
    BiquadD wrLp, wrHp, mbL1, mbL2, mbM1, mbM2;
    double cleanScale = 1.0;
    Down<OS> down;
};

}  // namespace lbx
