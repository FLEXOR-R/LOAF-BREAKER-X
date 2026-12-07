// LOAF BREAKER X: the small DSP blocks the engine is made of. Plain C++, no JUCE: the engine builds and is tested on
// its own (tests/render.cpp). Everything runs at the host's own rate; what bends a waveform hard runs oversampled.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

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

// a biquad (RBJ cookbook), direct form 2 transposed
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    float run(float x) {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set(float nb0, float nb1, float nb2, float a0, float na1, float na2) {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    void peak(float fs, float f, float q, float db) {
        float A = std::pow(10.0f, db / 40.0f), w = 2 * kPi * clampf(f, 10.0f, fs * 0.45f) / fs, al = std::sin(w) / (2 * q);
        set(1 + al * A, -2 * std::cos(w), 1 - al * A, 1 + al / A, -2 * std::cos(w), 1 - al / A);
    }
    void lowpass(float fs, float f, float q) {
        float w = 2 * kPi * clampf(f, 10.0f, fs * 0.45f) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass(float fs, float f, float q) {
        float w = 2 * kPi * clampf(f, 10.0f, fs * 0.45f) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass(float fs, float f, float q) {
        float w = 2 * kPi * clampf(f, 10.0f, fs * 0.45f) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set(al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
};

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

// a gentle loudness ceiling: linear up to the knee, then bends to 1
inline float softLimit(float x) {
    const float k = 0.7f;
    float a = std::fabs(x);
    if (a <= k) return x;
    float o = k + (1 - k) * std::tanh((a - k) / (1 - k));
    return x < 0 ? -o : o;
}

}  // namespace lbx
