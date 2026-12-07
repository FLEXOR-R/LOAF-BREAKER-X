// LOAF BREAKER X: the output's loudness as ITU-R BS.1770 / EBU R128 measure it, shown only (it never changes the
// sound). K-weighting (a high shelf, then a highpass), energy in 100 ms blocks: MOMENTARY over 400 ms, SHORT-TERM over
// 3 s, INTEGRATED gated (blocks under -70 LUFS left out, then those 10 LU under the mean of the rest; kept as a
// histogram of 0.1 LU, so nothing grows while it runs) and the TRUE PEAK (4x oversampled, 48 taps).
#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace lbx {

class Loudness {
public:
    void prepare(double fs) {
        rate = fs;
        // the K-weighting's two stages, worked out for this rate (BS.1770-4's own constants)
        {
            double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            double K = std::tan(3.141592653589793 * f0 / fs), Vh = std::pow(10.0, G / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
            double a0 = 1.0 + K / Q + K * K;
            s1 = {(Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0};
        }
        {
            double f0 = 38.13547087602444, Q = 0.5003270373238773;
            double K = std::tan(3.141592653589793 * f0 / fs), a0 = 1.0 + K / Q + K * K;
            s2 = {1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0};
        }
        blockLen = std::max(1, (int)std::lround(fs * 0.1));
        // the true peak's interpolator: 4 phases of 12 taps (a windowed sinc)
        for (int p = 0; p < 4; ++p)
            for (int k = 0; k < 12; ++k) {
                double d = (k - 6) + (1.0 - p * 0.25);   // the tap's distance from the point found, in samples
                double s = std::fabs(d) < 1e-9 ? 1.0 : std::sin(3.141592653589793 * d) / (3.141592653589793 * d);
                double w = 0.5 + 0.5 * std::cos(3.141592653589793 * d / 6.5);
                tp[p][k] = (float)(s * (std::fabs(d) < 6.5 ? w : 0.0));
            }
        reset();
    }
    void reset() {
        for (auto& z : zl) z = 0;
        for (auto& z : zr) z = 0;
        acc = 0; inBlock = 0; nb = 0;
        std::fill(ring, ring + 30, 0.0);
        std::fill(cnt, cnt + kBins, 0u);
        std::fill(esum, esum + kBins, 0.0);
        std::fill(hl, hl + 12, 0.0f); std::fill(hr, hr + 12, 0.0f);
        hp = 0;
        peak = 0;
        momentary = shortTerm = integrated = -99.0f;
    }
    void run(const float* l, const float* r, int n) {
        for (int i = 0; i < n; ++i) {
            double a = biq(s2, zl + 2, biq(s1, zl, l[i])), b = biq(s2, zr + 2, biq(s1, zr, r[i]));
            acc += a * a + b * b;
            truePeak(l[i], r[i]);
            if (++inBlock == blockLen) {
                ring[nb % 30] = acc / blockLen;
                ++nb;
                acc = 0; inBlock = 0;
                double m = mean(4), st = mean(30);
                momentary = lufs(m); shortTerm = lufs(st);
                if (nb >= 4 && momentary > -70.0f) {   // a 400 ms gating block every 100 ms (75 % overlap)
                    int bin = std::clamp((int)((momentary + 70.0f) * 10.0f), 0, kBins - 1);
                    ++cnt[bin]; esum[bin] += m;
                    integrated = gated();
                }
            }
        }
    }
    float momentary = -99, shortTerm = -99, integrated = -99;
    float truePeakDb() const { return peak > 1e-9f ? 20.0f * std::log10(peak) : -99.0f; }

private:
    struct Co { double b0, b1, b2, a1, a2; };
    static double biq(const Co& c, double* z, double x) {
        double y = c.b0 * x + z[0];
        z[0] = c.b1 * x - c.a1 * y + z[1];
        z[1] = c.b2 * x - c.a2 * y;
        return y;
    }
    double mean(int k) const {
        int m = (int)std::min<int64_t>(nb, k);
        if (!m) return 0;
        double s = 0;
        for (int i = 0; i < m; ++i) s += ring[(nb - 1 - i) % 30];
        return s / m;
    }
    static float lufs(double e) { return e > 1e-12 ? (float)(-0.691 + 10.0 * std::log10(e)) : -99.0f; }
    float gated() const {
        double s = 0; uint64_t c = 0;
        for (int i = 0; i < kBins; ++i) { s += esum[i]; c += cnt[i]; }
        if (!c) return -99.0f;
        float rel = lufs(s / (double)c) - 10.0f;
        s = 0; c = 0;
        for (int i = std::max(0, (int)((rel + 70.0f) * 10.0f)); i < kBins; ++i) { s += esum[i]; c += cnt[i]; }
        return c ? lufs(s / (double)c) : -99.0f;
    }
    void truePeak(float a, float b) {
        hl[hp] = a; hr[hp] = b;
        hp = (hp + 1) % 12;
        for (int p = 0; p < 4; ++p) {
            float x = 0, y = 0;
            for (int k = 0; k < 12; ++k) { int j = (hp + k) % 12; x += hl[j] * tp[p][k]; y += hr[j] * tp[p][k]; }
            peak = std::max(peak, std::max(std::fabs(x), std::fabs(y)));
        }
    }
    static constexpr int kBins = 760;   // -70 .. +6 LUFS in 0.1 LU
    double rate = 48000;
    Co s1{}, s2{};
    double zl[4] = {}, zr[4] = {}, acc = 0, ring[30] = {}, esum[kBins] = {};
    uint32_t cnt[kBins] = {};
    int64_t nb = 0;
    int blockLen = 4800, inBlock = 0, hp = 0;
    float tp[4][12] = {}, hl[12] = {}, hr[12] = {}, peak = 0;
};

}  // namespace lbx
