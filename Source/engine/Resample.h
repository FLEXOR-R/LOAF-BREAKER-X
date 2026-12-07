// LOAF BREAKER X: reading a sample at any speed. A windowed sinc (Kaiser, beta 8) whose cutoff follows the speed: played
// faster than its own rate, what would land past our Nyquist is filtered out where it is read, so a break pitched up or
// sped up folds nothing back. Tables for cutoffs an half octave apart (1 .. 1/16 of Nyquist), 256 phases a tap,
// interpolated between two phases; the taps grow as the cutoff falls (16 at 1, 256 at 1/16).
#pragma once
#include "Dsp.h"
#include <vector>

namespace lbx {

class SincBank {
public:
    static constexpr int P = 256;   // phases a tap
    static constexpr int NT = 9;    // tables: cutoff 2^(-i/2)
    SincBank() {
        auto bessel = [](double x) { double s = 1, t = 1; for (int k = 1; k < 50; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const double beta = 8.0, i0b = bessel(beta);
        for (int i = 0; i < NT; ++i) {
            Table& T = tab[i];
            T.fc = std::pow(2.0, -0.5 * i) * 0.92;          // (0.92: the transition band below Nyquist)
            T.taps = 2 * (int)std::ceil(8.0 / T.fc);
            int half = T.taps / 2, n = T.taps * P + 1;
            T.h.resize((size_t)n + 1);
            for (int m = 0; m <= n; ++m) {
                double d = (double)m / P - half;              // the distance from the point read, in samples
                double s = std::fabs(d) < 1e-12 ? T.fc : std::sin(3.14159265358979 * T.fc * d) / (3.14159265358979 * d);
                double r = d / half, w = std::fabs(r) >= 1 ? 0.0 : bessel(beta * std::sqrt(1 - r * r)) / i0b;
                T.h[(size_t)m] = (float)(s * w);
            }
        }
    }
    static const SincBank& get() { static SincBank b; return b; }
    // the table for a read at this many source samples per output sample (its cutoff at or under 1/step)
    int pick(double step) const {
        int i = 0;
        while (i + 1 < NT && tab[i].fc > 0.92 / std::max(step, 1.0) * 1.0001) ++i;
        return i;
    }
    // the value at pos of a looped signal d of n samples (the loop's ends meet)
    float read(const float* d, int n, double pos, int ti) const {
        const Table& T = tab[ti];
        int half = T.taps / 2;
        double fl = std::floor(pos);
        int i = (int)fl;
        double fr = pos - fl;
        double fp = (1.0 - fr) * P;                 // the first tap's place in the table, then P further each tap
        int m0 = (int)fp;
        float a = (float)(fp - m0);
        const float* h = T.h.data() + m0;
        float acc = 0;
        int k0 = i - half + 1;
        if (k0 >= 0 && k0 + T.taps <= n) {
            const float* x = d + k0;
            for (int j = 0; j < T.taps; ++j, h += P) acc += x[j] * (h[0] + a * (h[1] - h[0]));
        } else {
            for (int j = 0; j < T.taps; ++j, h += P) {
                int k = (k0 + j) % n;
                if (k < 0) k += n;
                acc += d[k] * (h[0] + a * (h[1] - h[0]));
            }
        }
        return acc;
    }
private:
    struct Table { double fc = 1; int taps = 16; std::vector<float> h; };
    Table tab[NT];
};

}  // namespace lbx
