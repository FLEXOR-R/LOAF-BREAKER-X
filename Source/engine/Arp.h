// LOAF BREAKER X: the ARP's effects as black keys (the FM-1's ARP page, rethought): on the break while a key holds them.
// RISE a highpass climbing over a bar, coming back over a quarter of one once let go (the FM-1's RETURN); DIVE a lowpass
// falling over a bar; RADIO a narrow band, lightly driven; JET a flanger swept over a bar; PAN the break from side to side
// on the 8ths; BOOM its lows lifted; CRUSH its bits down (a rounded staircase, at 4x, its antiderivative's); LO-FI a
// worn tape's band and wobble; DIST driven hard (tanh at 4x, its antiderivative's); RING a ring at 523 Hz; CHOP cut on
// and off each 32nd; PUMP (the FM-1's ARP DUCK) down on each beat and back. Each fades in and out over 5 ms.
#pragma once
#include "Dsp.h"

namespace lbx {

enum ArpFx { AX_RISE, AX_DIVE, AX_RADIO, AX_JET, AX_PAN, AX_BOOM, AX_CRUSH, AX_LOFI, AX_DIST, AX_RING, AX_CHOP, AX_PUMP, AX_N };

class ArpBank {
public:
    void prepare(float sampleRate) {
        fs = sampleRate;
        fadeK = 1.0f - std::exp(-1.0f / (0.005f * fs));
        jl.assign((size_t)(0.02f * fs) + 4, 0.0f); jr = jl; jw = 0;
        for (auto& s : st) s = State();
        rL.reset(); rR.reset(); dL.reset(); dR.reset(); b1L.reset(); b1R.reset(); b2L.reset(); b2R.reset();
        boomL.lowShelf(fs, 110.0, 9.0); boomR = boomL;
        lfHpL.highpass(fs, 140.0, 0.707); lfHpR = lfHpL; lfLpL.lowpass(fs, 3400.0, 0.9); lfLpR = lfLpL;
        lfL.assign((size_t)(0.01f * fs) + 4, 0.0f); lfR = lfL; lfW = 0;
        for (auto* u : {&upL, &upR}) u->reset();
        for (auto* d : {&dnL, &dnR}) d->reset();
        b1L.bandpass(fs, 1200.0, 1.0); b1R = b1L; b2L = b1L; b2R = b1L;
    }
    bool busy() const { for (auto& s : st) if (s.amt > 0 || s.on) return true; return false; }
    // in place on the break; on: a bit each AX_*; per: 16ths a sample
    void run(float* L, float* R, int n, uint32_t on, double per, double pos16 = 0) {
        for (int a = 0; a < AX_N; ++a) {
            bool o = (on >> a) & 1u;
            if (o && !st[a].on) st[a].held = 0;   // a press: its sweep from the start
            st[a].on = o;
        }
        if (!busy()) return;
        double bar = 16.0 / per;   // samples a bar
        for (int i = 0; i < n; ++i) {
            for (int a = 0; a < AX_N; ++a) {
                State& s = st[a];
                float tgt = s.on ? 1.0f : 0.0f;
                if (a == AX_RISE && !s.on && s.sweep > 0) tgt = 1.0f;   // RISE stays while its sweep comes back down
                s.amt += (tgt - s.amt) * fadeK;
                if (s.amt < 1e-4f && !s.on) s.amt = 0;
                if (s.on) { s.held += 1.0; s.sweep = (float)std::min(1.0, s.held / (a == AX_RISE ? bar * riseBars : bar)); }
                else if (a == AX_RISE && s.sweep > 0) s.sweep = std::max(0.0f, s.sweep - (float)(4.0 / bar));   // RETURN: a quarter bar
                else if (s.amt == 0) s.sweep = 0;
            }
            float l = L[i], r = R[i];
            if (st[AX_RISE].amt > 0) {
                if ((cnt & 15) == 0) { float hz = 20.0f * std::pow(100.0f, st[AX_RISE].sweep); rL.set(fs, hz, 1.4f); rR.set(fs, hz, 1.4f); }
                float lo, bp, hi, lo2, bp2, hi2;
                rL.run(l, lo, bp, hi); rR.run(r, lo2, bp2, hi2);
                l += st[AX_RISE].amt * (hi - l); r += st[AX_RISE].amt * (hi2 - r);
            }
            if (st[AX_DIVE].amt > 0) {
                if ((cnt & 15) == 0) { float hz = 20000.0f * std::pow(0.01f, st[AX_DIVE].sweep); dL.set(fs, hz, 1.2f); dR.set(fs, hz, 1.2f); }
                float lo, bp, hi, lo2, bp2, hi2;
                dL.run(l, lo, bp, hi); dR.run(r, lo2, bp2, hi2);
                l += st[AX_DIVE].amt * (lo - l); r += st[AX_DIVE].amt * (lo2 - r);
            }
            if (st[AX_RADIO].amt > 0) {   // two bandpasses round 1.2 kHz (its harmonics stay far under Nyquist), driven
                float wl = std::tanh(2.0f * b2L.run(b1L.run(l))) * 1.3f, wr = std::tanh(2.0f * b2R.run(b1R.run(r))) * 1.3f;
                l += st[AX_RADIO].amt * (wl - l); r += st[AX_RADIO].amt * (wr - r);
            }
            if (st[AX_JET].amt > 0) {   // a flanger: 0.5 - 6 ms swept once over the bar held, its feedback 0.6
                float sw = 0.5f - 0.5f * std::cos(6.2831853f * (float)std::fmod(st[AX_JET].held / bar, 1.0));
                float d = (0.0005f + 0.0055f * sw) * fs;
                float yl = readJ(jl, d), yr = readJ(jr, d);
                jl[(size_t)jw] = l + 0.6f * yl; jr[(size_t)jw] = r + 0.6f * yr;
                if (++jw >= (int)jl.size()) jw = 0;
                l += st[AX_JET].amt * 0.5f * yl; r += st[AX_JET].amt * 0.5f * yr;
            }
            if (st[AX_PAN].amt > 0) {   // side to side, a cycle every two 8ths
                panPh += per / 4.0; panPh -= std::floor(panPh);
                float p = std::sin(6.2831853f * (float)panPh) * 0.85f * st[AX_PAN].amt;
                l *= 1.0f - std::max(0.0f, p); r *= 1.0f + std::min(0.0f, p);
            }
            if (st[AX_BOOM].amt > 0) {
                float wl = (float)boomL.run(l), wr = (float)boomR.run(r);
                l += st[AX_BOOM].amt * (wl - l); r += st[AX_BOOM].amt * (wr - r);
            }
            if (st[AX_CRUSH].amt > 0 || st[AX_DIST].amt > 0) {   // the two shapes at 4x (antiderivatives between samples)
                float u2[kOs], v2[kOs];
                upL.run(l, u2); upR.run(r, v2);
                for (int k = 0; k < kOs; ++k) { u2[k] = shape2(u2[k], aL); v2[k] = shape2(v2[k], aR); }
                float wl = dnL.run(u2), wr = dnR.run(v2);
                float a = std::max(st[AX_CRUSH].amt, st[AX_DIST].amt);
                l += a * (wl - l); r += a * (wr - r);
            }
            if (st[AX_LOFI].amt > 0) {   // a worn tape: 140 Hz - 3.4 kHz, a slow wobble (0.7 Hz, 0.6 ms), a little saturation
                lfPh += 0.7 / fs; lfPh -= std::floor(lfPh);
                lfL[(size_t)lfW] = l; lfR[(size_t)lfW] = r;
                float d = (0.0012f + 0.0006f * std::sin(6.2831853f * (float)lfPh)) * fs;
                float yl = readLf(lfL, d), yr = readLf(lfR, d);
                if (++lfW >= (int)lfL.size()) lfW = 0;
                float wl = 1.2f * std::tanh(0.9f * (float)lfLpL.run(lfHpL.run(yl))), wr = 1.2f * std::tanh(0.9f * (float)lfLpR.run(lfHpR.run(yr)));
                l += st[AX_LOFI].amt * (wl - l); r += st[AX_LOFI].amt * (wr - r);
            }
            if (st[AX_RING].amt > 0) {   // a ring at 523 Hz
                ringPh += 523.25 / fs; ringPh -= std::floor(ringPh);
                float c = std::sin(6.2831853f * (float)ringPh);
                l += st[AX_RING].amt * (l * c - l); r += st[AX_RING].amt * (r * c - r);
            }
            double p16 = pos16 + (double)i * per;   // where the beat is (16ths)
            if (st[AX_CHOP].amt > 0) {   // on, off, each 32nd (1.5 ms edges)
                float tgt = std::fmod(p16 * 2.0, 2.0) < 1.0 ? 1.0f : 0.0f;
                chopG += (tgt - chopG) * (1.0f - std::exp(-1.0f / (0.0015f * fs)));
                float g = 1.0f + st[AX_CHOP].amt * (chopG - 1.0f);
                l *= g; r *= g;
            }
            if (st[AX_PUMP].amt > 0) {   // down at each beat, back over it (a sidechain's curve)
                double b = std::fmod(p16, 4.0) / 4.0;   // 0..1 through the beat
                float g = 1.0f - 0.85f * (float)std::exp(-b / 0.22) * (float)std::min(1.0, b / 0.01 + 0.0);
                g = 1.0f + st[AX_PUMP].amt * (g - 1.0f);
                l *= g; r *= g;
            }
            L[i] = l; R[i] = r;
            ++cnt;
        }
    }
    float sweepOf(int a) const { return st[a].sweep; }
    float amtOf(int a) const { return st[a].amt; }
    double riseBars = 1.0;   // RISE's climb in bars (a key: one; BUILD: its length)
    void cut(int a) { st[a].on = false; st[a].amt = 0; st[a].sweep = 0; st[a].held = 0; }

private:
    // CRUSH (6 bits: a staircase rounded, u - sin(2 pi u) / 2 pi, its integral exact) and DIST (tanh(5 x) 0.75), at 4x, the
    // first that is on (both: CRUSH then DIST); first-order antiderivative anti-aliasing between the samples
    struct Ad { double xp = 0, Fp = 0; bool first = true; };
    float shape2(float x, Ad* a) {
        float y = x;
        if (st[AX_CRUSH].amt > 0) y = (float)adaa(a[0], y, true);
        if (st[AX_DIST].amt > 0) y = (float)adaa(a[1], y, false);
        return y;
    }
    static double crushF(double x) { const double q = 32.0; double u = std::clamp(x, -1.0, 1.0) * q; return (u - std::sin(6.283185307179586 * u) / 6.283185307179586) / q; }
    static double crushI(double x) {
        const double q = 32.0, top = (q - std::sin(6.283185307179586 * q) / 6.283185307179586) / q;
        double ax = std::fabs(x), over = 0;
        if (ax > 1.0) { over = ax - 1.0; ax = 1.0; }
        double u = ax * q;
        return (0.5 * u * u + std::cos(6.283185307179586 * u) / 39.47841760435743) / (q * q) + over * top;
    }
    static double lc(double y) { double a = std::fabs(y); return a + std::log1p(std::exp(-2.0 * a)) - 0.6931471805599453; }
    static double adaa(Ad& s, double x, bool crush) {
        auto f = [crush](double v) { return crush ? crushF(v) : 0.75 * std::tanh(5.0 * v); };
        auto F = [crush](double v) { return crush ? crushI(v) : 0.75 / 5.0 * lc(5.0 * v); };
        double Fx = F(x);
        if (s.first) { s.first = false; s.xp = x; s.Fp = Fx; return f(x); }
        double dx = x - s.xp, y = std::fabs(dx) > 1e-6 ? (Fx - s.Fp) / dx : f(0.5 * (x + s.xp));
        s.xp = x; s.Fp = Fx;
        return y;
    }
    float readLf(const std::vector<float>& b, float d) const {
        int n2 = (int)b.size();
        float p = (float)lfW - d;
        while (p < 0) p += (float)n2;
        int i0 = (int)p, i1 = i0 + 1 >= n2 ? 0 : i0 + 1;
        float fr = p - (float)i0;
        return b[(size_t)i0] + fr * (b[(size_t)i1] - b[(size_t)i0]);
    }
    static constexpr int kOs = 4;
    Up<kOs> upL, upR;
    Down<kOs> dnL, dnR;
    Ad aL[2], aR[2];
    BiquadT<double> lfHpL, lfHpR, lfLpL, lfLpR;
    std::vector<float> lfL, lfR;
    int lfW = 0;
    double lfPh = 0, ringPh = 0;
    float chopG = 1;
    float readJ(const std::vector<float>& b, float d) const {
        int n = (int)b.size();
        float p = (float)jw - d;
        while (p < 0) p += (float)n;
        int i0 = (int)p, i1 = i0 + 1 >= n ? 0 : i0 + 1;
        float fr = p - (float)i0;
        return b[(size_t)i0] + fr * (b[(size_t)i1] - b[(size_t)i0]);
    }
    struct State { bool on = false; float amt = 0, sweep = 0; double held = 0; };
    State st[AX_N];
    float fs = 48000, fadeK = 0.01f;
    unsigned cnt = 0;
    double panPh = 0;
    Svf rL, rR, dL, dR;
    BiquadT<double> boomL, boomR;
    Biquad b1L, b1R, b2L, b2R;
    std::vector<float> jl, jr;
    int jw = 0;
};

}  // namespace lbx
