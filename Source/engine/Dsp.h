// LOAF BREAKER X: the small DSP blocks the engine is made of. Plain C++, no JUCE: the engine builds and is tested on
// its own (tests/render.cpp). Everything runs at the host's own rate; what bends a waveform hard runs oversampled.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lbx {

constexpr float kPi = 3.14159265358979f;
inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }
inline float semis(float s) { return std::exp2(s / 12.0f); }

// a fast, repeatable noise source
struct Rng {
    uint32_t s = 0x12345678u;
    float next() { s = s * 1664525u + 1013904223u; return (float)(int32_t)s * (1.0f / 2147483648.0f); }
};

// a biquad (RBJ cookbook), direct form 2 transposed; its coefficients worked out in double, run in T
template <class T>
struct BiquadT {
    T b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    T run(T x) {
        T y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set(double nb0, double nb1, double nb2, double a0, double na1, double na2) {
        b0 = (T)(nb0 / a0); b1 = (T)(nb1 / a0); b2 = (T)(nb2 / a0); a1 = (T)(na1 / a0); a2 = (T)(na2 / a0);
    }
    static double w0(double fs, double f) { return 2 * 3.14159265358979323846 * std::clamp(f, 10.0, fs * 0.45) / fs; }
    void peak(double fs, double f, double q, double db) {
        double A = std::pow(10.0, db / 40.0), w = w0(fs, f), al = std::sin(w) / (2 * q);
        set(1 + al * A, -2 * std::cos(w), 1 - al * A, 1 + al / A, -2 * std::cos(w), 1 - al / A);
    }
    void lowpass(double fs, double f, double q) {
        double w = w0(fs, f), c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass(double fs, double f, double q) {
        double w = w0(fs, f), c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass(double fs, double f, double q) {
        double w = w0(fs, f), c = std::cos(w), al = std::sin(w) / (2 * q);
        set(al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void lowShelf(double fs, double f, double db, double q = 0.707) {
        double A = std::pow(10.0, db / 40.0), w = w0(fs, f), c = std::cos(w), al = std::sin(w) / (2 * q), sa = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
            (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void highShelf(double fs, double f, double db, double q = 0.707) {
        double A = std::pow(10.0, db / 40.0), w = w0(fs, f), c = std::cos(w), al = std::sin(w) / (2 * q), sa = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
            (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
    // its response at f Hz, in dB (the curves on the screen)
    double magDb(double f, double fs) const {
        double w = 2 * 3.14159265358979323846 * f / fs, c1 = std::cos(w), s1 = std::sin(w), c2 = std::cos(2 * w), s2 = std::sin(2 * w);
        double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2), dr = 1 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
        return 10.0 * std::log10((nr * nr + ni * ni) / (dr * dr + di * di) + 1e-30);
    }
};
using Biquad = BiquadT<float>;
using BiquadD = BiquadT<double>;

// a state-variable filter (Simper / Cytomic), for sweeps: no zipper when its cutoff moves every sample
struct Svf {
    float ic1 = 0, ic2 = 0, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    void reset() { ic1 = ic2 = 0; }
    void set(float fs, float f, float q) {
        g = std::tan(kPi * clampf(f, 10.0f, fs * 0.49f) / fs);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    // low, band, high at once
    void run(float x, float& lo, float& bp, float& hi) {
        float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        lo = v2; bp = v1; hi = x - k * v1 - v2;
    }
};

// R x down to 1x: a windowed-sinc lowpass (Kaiser, beta 9, 32 R - 1 taps at the high rate, cut at 0.94 x the low
// Nyquist, ~90 dB down past it) worked out only at the kept samples. Images folding back land above 20 kHz at 44.1
// and 48 kHz.
template <int R>
struct Down {
    static constexpr int L = 32 * R - 1;
    float h[L];
    float buf[2 * L] = {};
    int pos = 0;
    Down() {
        auto bessel = [](double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const double fc = 0.47 / R, beta = 9.0, i0b = bessel(beta);
        double sum = 0;
        for (int i = 0; i < L; ++i) {
            double m = i - (L - 1) / 2.0, x = 2 * m / (L - 1);
            double sinc = 2 * i == L - 1 ? 2 * fc : std::sin(2 * 3.14159265358979 * fc * m) / (3.14159265358979 * m);
            h[(size_t)i] = (float)(sinc * bessel(beta * std::sqrt(std::max(0.0, 1 - x * x))) / i0b);
            sum += h[(size_t)i];
        }
        for (int i = 0; i < L; ++i) h[(size_t)i] = (float)(h[(size_t)i] / sum);
    }
    float run(const float* x) {   // x[0..R-1], oldest first
        for (int k = 0; k < R; ++k) {
            buf[(size_t)pos] = buf[(size_t)(pos + L)] = x[k];
            pos = pos + 1 == L ? 0 : pos + 1;
        }
        const float* p = buf + pos;   // the last L samples, oldest first
        float acc = 0;
        for (int i = 0; i < L; ++i) acc += h[i] * p[i];
        return acc;
    }
    void reset() { std::fill(buf, buf + 2 * L, 0.0f); pos = 0; }
};
using Down4 = Down<4>;
// 1x up to R x: the same Kaiser lowpass on the samples stuffed with zeros, worked out by phase (the ARP's DIST and CRUSH
// run at 2x between this and a Down<2>)
template <int R>
struct Up {
    static constexpr int L = 32 * R - 1, N = (L + R - 1) / R;
    float h[L];
    float buf[2 * N] = {};
    int pos = 0;
    Up() { Down<R> d; for (int i = 0; i < L; ++i) h[i] = d.h[i] * (float)R; }
    void run(float x, float* y) {   // y[0..R-1], oldest first
        buf[pos] = buf[pos + N] = x;
        pos = pos + 1 == N ? 0 : pos + 1;
        const float* p = buf + pos;   // the last N inputs, oldest first: p[N - 1] the newest
        for (int ph = 0; ph < R; ++ph) {
            float acc = 0;
            for (int k = 0; ph + k * R < L; ++k) acc += h[ph + k * R] * p[N - 1 - k];
            y[ph] = acc;
        }
    }
    void reset() { std::fill(buf, buf + 2 * N, 0.0f); pos = 0; }
};

// a fixed delay of up to N samples (stereo or mono pairs of them)
template <int N>
struct Delay {
    float b[N] = {};
    int w = 0, d = 0;
    void set(int samples) { d = std::clamp(samples, 0, N - 1); }
    float run(float x) {
        b[w] = x;
        int r = w - d; if (r < 0) r += N;
        w = w + 1 == N ? 0 : w + 1;
        return b[r];
    }
    void reset() { std::fill(b, b + N, 0.0f); }
};

// the peak between samples: the signal rebuilt at 1/4, 1/2 and 3/4 of the way to the next sample (a 12-tap windowed
// sinc), as a DAC will; what a true-peak meter reads
struct InterPeak {
    float h[3][12];
    float xl[12] = {}, xr[12] = {};
    int w = 0;
    InterPeak() {
        for (int p = 0; p < 3; ++p)
            for (int k = 0; k < 12; ++k) {
                double d = (k - 6) + 1.0 - (p + 1) * 0.25;   // from the point rebuilt, in samples
                double sc = std::sin(3.141592653589793 * d) / (3.141592653589793 * d);
                h[p][k] = (float)(sc * (0.5 + 0.5 * std::cos(3.141592653589793 * d / 6.5)));
            }
    }
    // the largest of the last samples' neighbourhood (6 samples late: the filter's centre)
    float run(float l, float r) {
        xl[w] = l; xr[w] = r;
        w = (w + 1) % 12;
        float pk = std::max(std::fabs(xl[(w + 5) % 12]), std::fabs(xr[(w + 5) % 12]));
        for (int p = 0; p < 3; ++p) {
            float a = 0, b = 0;
            for (int k = 0; k < 12; ++k) { int j = (w + k) % 12; a += xl[j] * h[p][k]; b += xr[j] * h[p][k]; }
            pk = std::max(pk, std::max(std::fabs(a), std::fabs(b)));
        }
        return pk;
    }
};

// the master's ceiling: a look-ahead limiter on the true peak (between the samples too). The signal waits `look`
// samples while the gain comes down to meet its peak, so nothing is clipped (no distortion: nothing folds back), then
// lets go over `release`. Stereo linked.
class Limiter {
public:
    void prepare(float fs, float lookMs = 1.5f, float releaseMs = 80.0f) {
        look = std::clamp((int)(fs * lookMs * 0.001f), 8, kMax - 8);
        rel = 1.0f - std::exp(-1.0f / (fs * releaseMs * 0.001f));
        dl.set(look - 6); dr.set(look - 6); dl.reset(); dr.reset();   // (the peak finder is 6 samples late already)
        ip = InterPeak();
        std::fill(need, need + kMax, 1.0f);
        g = 1; w = 0;
    }
    int latency() const { return look; }
    float ceiling = 0.966f;   // -0.3 dB
    // in place; returns the gain applied (meters)
    float run(float& l, float& r) {
        float pk = ip.run(l, r);
        float l6 = ip.xl[(ip.w + 5) % 12], r6 = ip.xr[(ip.w + 5) % 12];   // the sample at the peak finder's centre
        need[w] = pk > ceiling ? ceiling / pk : 1.0f;
        w = w + 1 == look ? 0 : w + 1;
        float m = 1.0f;   // the least gain asked within the look-ahead
        for (int i = 0; i < look; ++i) m = std::min(m, need[i]);
        if (m < g) g = std::max(m, g - (g - m) * 4.0f / (float)look);   // down fast enough to meet the peak in time
        else g += (m - g) * rel;
        l = dl.run(l6) * g; r = dr.run(r6) * g;
        if (std::fabs(l) > ceiling) l = l > 0 ? ceiling : -ceiling;   // (the ramp's last sample, rarely)
        if (std::fabs(r) > ceiling) r = r > 0 ? ceiling : -ceiling;
        return g;
    }
private:
    static constexpr int kMax = 512;
    Delay<kMax> dl, dr;
    float need[kMax];
    InterPeak ip;
    float g = 1, rel = 0.001f;
    int look = 64, w = 0;
};

// the DUB: a stereo echo the break is thrown into (only while the key is held, its tail ringing on), each repeat darker
// and thinner (a lowpass and a highpass in the loop), the other side's a 16th later (ping-pong feel)
class DubDelay {
public:
    void prepare(float sampleRate) {
        fs = sampleRate;
        n = (int)(fs * 2.2f) + 8;   // 3/16 down to 60 BPM
        bl.assign((size_t)n, 0.0f); br.assign((size_t)n, 0.0f);
        w = 0; quiet = 1 << 30;
        lpL.lowpass(fs, 2800.0, 0.6); lpR = lpL;
        hpL.highpass(fs, 160.0, 0.6); hpR = hpL;
    }
    // adds the echoes into l, r; the send (0..1) glides; delay in samples
    void run(float* l, float* r, int m, float send, float delay, float feedback = 0.55f) {
        if (bl.empty()) return;
        float sk = 1.0f - std::exp(-1.0f / (0.004f * fs));
        if (send < 1e-4f && sendG < 1e-4f && quiet > n) return;   // nothing went in for longer than the line: nothing in it
        int d = std::clamp((int)delay, 1, n - 1);
        for (int i = 0; i < m; ++i) {
            sendG += (send - sendG) * sk;
            int rd = w - d; if (rd < 0) rd += n;
            float yl = bl[(size_t)rd], yr = br[(size_t)rd];
            float fl = hpL.run(lpL.run(yl)), fr = hpR.run(lpR.run(yr));
            bl[(size_t)w] = l[i] * sendG + fr * feedback;   // the sides crossed: it wanders left and right
            br[(size_t)w] = r[i] * sendG + fl * feedback;
            w = w + 1 == n ? 0 : w + 1;
            l[i] += yl * 0.8f; r[i] += yr * 0.8f;
            // the line goes quiet only once nothing has gone in, nor come out, for longer than it is
            bool still = std::fabs(bl[(size_t)(w ? w - 1 : n - 1)]) + std::fabs(yl) + std::fabs(yr) < 1e-6f;
            quiet = still ? quiet + 1 : 0;
        }
    }
    void reset() { std::fill(bl.begin(), bl.end(), 0.0f); std::fill(br.begin(), br.end(), 0.0f); quiet = 1 << 30; sendG = 0; }
private:
    float fs = 48000, sendG = 0;
    int n = 0, w = 0, quiet = 1 << 30;
    std::vector<float> bl, br;
    Biquad lpL, lpR, hpL, hpR;
};

// a gentle loudness ceiling: linear up to the knee, then bends to 1
inline float softLimit(float x) {
    const float k = 0.7f;
    float a = std::fabs(x);
    if (a <= k) return x;
    float o = k + (1 - k) * std::tanh((a - k) / (1 - k));
    return x < 0 ? -o : o;
}

}  // namespace lbx
