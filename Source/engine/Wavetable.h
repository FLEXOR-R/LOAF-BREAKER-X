// LOAF BREAKER X: DISTO's wavetable (the firmware's 0.9.129, KICK › DIST › WT, rethought). Four tables of nine curves,
// CLASSIC FAT FOLD DIGITAL, as the FM-1's: POSITION blends two neighbouring curves, SCAN moves the place at the hit and
// lets it come back as the pitch falls, TABLE picks the set. Here every curve is its formula (the FM-1 reads 129 points),
// its steps and jumps rounded so nothing folds back, and its integral is known: the kick's ADAA1 takes
// (F(x) - F(x')) / (x - x') as for its own shapes. F is built once (a cubic Hermite through F with f as its slope, on a
// grid fine near 0 and coarse far out for the saturating curves, one period for the folding ones).
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

namespace lbx {

constexpr int WT_TABLES = 4, WT_CURVES = 9, WT_N = WT_TABLES * WT_CURVES;

inline const char* wtTableName(int t) {
    static const char* N[WT_TABLES] = {"CLASSIC", "FAT", "FOLD", "DIGITAL"};
    return N[std::clamp(t, 0, WT_TABLES - 1)];
}
inline const char* wtCurveName(int k) {
    static const char* N[WT_N] = {
        "FOLD", "CLIP", "CRUSH", "RECT", "TUBE", "HALF", "SINE", "WRAP", "FUZZ",
        "SOFT", "TAPE", "WARM", "THICK", "DIODE", "HARD", "BUZZ", "GRIND", "SQUARE",
        "SINE", "ROUND", "FOLD 2", "FOLD 3", "TWIN", "SHARP", "FOLD 5", "RIPPLE", "FOLD 7",
        "STEPS", "BITS", "CRUSH 8", "CRUSH 2", "OCTAVE", "GATE", "SPIKE", "GLITCH", "PULSE"};
    return N[std::clamp(k, 0, WT_N - 1)];
}
// the folding curves (one period of 4 in h, read round and round)
inline bool wtPeriodic(int k) {
    static const bool P[WT_N] = {1, 0, 1, 0, 0, 0, 1, 1, 0,  0, 0, 0, 0, 0, 0, 0, 0, 0,
                                 1, 1, 1, 1, 1, 1, 1, 1, 1,  0, 0, 1, 1, 1, 0, 0, 1, 1};
    return P[std::clamp(k, 0, WT_N - 1)];
}

namespace wt {
constexpr double kPiD = 3.141592653589793;
inline double soft(double x) { return x / (1.0 + std::fabs(x)); }
inline double clip1(double x) { return std::clamp(x, -1.0, 1.0); }
inline double frac(double x) { return x - std::floor(x); }
// the triangle fold, its corners rounded (asin of a sine just under 1): a sharp corner's harmonics never end
inline double fold(double h) {
    static const double R = 0.97, K = 1.0 / std::asin(0.97);
    return std::asin(R * std::sin(kPiD * 0.5 * h)) * K;
}
// a step rounded: flat on each whole number, steepest half way (u - sin 2 pi u / 2 pi, VST-X's CRUSH)
inline double sround(double u) { return u - std::sin(2.0 * kPiD * u) / (2.0 * kPiD); }
// toward 0 by steps (the firmware's (int) cast), rounded the same way
inline double strunc(double u) { double a = std::fabs(u); return std::copysign(std::max(0.0, sround(a - 0.5)), u); }
// a smooth step 0 .. 1 over [a, b]
inline double sstep(double a, double b, double x) { double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }
// a saw whose drop is a curve (0.4 of h) instead of a jump
inline double swrap(double h) {
    double u = frac(h * 0.5 + 0.5), w = 0.2;   // in the saw's own period of 1
    double up = 2.0 * u - 1.0;
    if (u < 1.0 - w) return up;
    double t = (u - (1.0 - w)) / w;   // 0 .. 1: from the top down to -1
    double top = 2.0 * (1.0 - w) - 1.0;
    return top + (-1.0 - top) * (0.5 - 0.5 * std::cos(kPiD * t));
}
}  // namespace wt

// curve k at h (k = table x 9 + curve), as the firmware's tools/make_wavetable.py has them, the steps rounded
inline double wtCurve(int k, double h) {
    using namespace wt;
    const double P = kPiD;
    switch (k) {
    // CLASSIC: D+'s nine
    case 0: return fold(h);
    case 1: { double c = clip1(h); return c * (1.5 - 0.5 * c * c) * 0.95 + 0.05 * c; }   // CLIP (its corner rounded)
    case 2: return strunc(fold(h) * 4.0) * 0.25;
    case 3: return 2.0 * std::fabs(soft(h));
    case 4: return h > 0 ? soft(h * 1.8) : 0.6 * soft(h * 0.7);
    case 5: return h > 0 ? 2.0 * soft(h * 1.5) : 0.0;
    case 6: return std::sin(2 * P * h * 0.25);
    case 7: return swrap(h);
    case 8: return soft(h * 6.0) * 1.15;
    // FAT
    case 9: return std::tanh(h);
    case 10: { double t = std::tanh(h); return std::tanh(h + 0.25 * t * t); }
    case 11: { double t = std::tanh(h); return (t + 0.55 * t * t) / 1.2; }
    case 12: { double c = clip1(h); return 1.5 * c - 0.5 * c * c * c; }
    case 13: return h > 0 ? std::tanh(2.2 * h) : 0.35 * std::tanh(0.8 * h);
    case 14: { double c = clip1(h * 1.5); return c * (1.5 - 0.5 * c * c) * 0.9 + 0.1 * c; }   // HARD (rounded at the top)
    case 15: return std::tanh(h * 4.0);
    case 16: { double t = std::tanh(h); return std::tanh(5.0 * h + 1.2 * t * t) * 0.95; }
    case 17: return std::tanh(h * 14.0) * 0.92;
    // FOLD
    case 18: return std::sin(2 * P * h * 0.25);
    case 19: return std::sin(P / 2 * fold(h));
    case 20: return std::sin(P * h);
    case 21: return std::sin(3 * P * h / 2);
    case 22: return 0.6 * fold(h) + 0.4 * std::sin(3 * P * h / 2);
    case 23: { double v = fold(h), a = std::fabs(v); return std::copysign(std::sqrt(a + 0.01) - 0.1, v) / (std::sqrt(1.01) - 0.1); }
    case 24: return std::sin(5 * P * h / 2);
    case 25: return 0.7 * fold(h) + 0.3 * std::sin(7 * P * h / 2);
    case 26: return std::sin(7 * P * h / 2);
    // DIGITAL
    case 27: return sround(std::tanh(h) * 3.0) / 3.0;
    case 28: return sround(clip1(h) * 2.0) / 2.0;
    case 29: return strunc(fold(h) * 8.0) * 0.125;
    case 30: return strunc(fold(h) * 2.0) * 0.5;
    case 31: { double v = std::sin(2 * P * h * 0.25); return 2.0 * (std::sqrt(v * v + 0.01) - 0.1) / (std::sqrt(1.01) - 0.1) - 0.6; }
    case 32: { double a = std::fabs(h); return a < 0.3 ? 0.0 : std::copysign(std::min(1.0, (a - 0.3) * 2.0) * sstep(0.3, 0.45, a), h); }
    case 33: { double c = clip1(h); return c * c * c * 0.4 + std::tanh(h * 3.0) * 0.6; }
    case 34: return strunc(std::sin(3 * P * h / 2) * 3.0) / 3.0;   // (5 folds there: too steep to stay clean)
    case 35: { double s = std::sin(3 * P * h / 2); return std::copysign(0.85 * sstep(0.05, 0.45, std::fabs(s)), s); }
    }
    return std::tanh(h);
}

// each curve's integral, F(h) = the integral of f from 0 to h, built once
class WtBank {
public:
    static const WtBank& get() { static const WtBank b; return b; }
    // the saturating curves are read on s = h / (1 + |h|): S nodes over -1 .. 1, fine near 0; past the last, f flat
    static constexpr int S = 4096, PN = 2048;   // (PN nodes over one period of 4)
    double F(int k, double h) const {
        const Curve& c = cv[k];
        if (c.per) {
            double q = std::floor((h + 1.0) * 0.25), r = h - 4.0 * q;   // r in -1 .. 3
            return q * c.period + herm(c, r, -1.0, 4.0 / PN, PN);
        }
        double hm = c.h.back();
        if (h >= hm) return c.F.back() + c.f.back() * (h - hm);
        if (h <= -hm) return c.F.front() + c.f.front() * (h + hm);
        double s = h / (1.0 + std::fabs(h));
        // (the nodes are s = -1 + 2 (j + 1) / S, j = 0 .. S - 2: the ends left out)
        int i = std::clamp((int)std::floor((s + 1.0) * 0.5 * S) - 1, 0, S - 3);
        while (i > 0 && c.h[(size_t)i] > h) --i;
        while (i < S - 3 && c.h[(size_t)i + 1] < h) ++i;
        return hermAt(c, i, h);
    }
    // f as F's slope sees it (past the last node of a saturating curve: flat)
    double f(int k, double h) const {
        const Curve& c = cv[k];
        if (!c.per) h = std::clamp(h, c.h.front(), c.h.back());
        return wtCurve(k, h);
    }
private:
    struct Curve { bool per; double period = 0; std::vector<double> h, f, F; };
    Curve cv[WT_N];
    static double hermAt(const Curve& c, int i, double h) {
        double h0 = c.h[(size_t)i], h1 = c.h[(size_t)i + 1], d = h1 - h0, t = (h - h0) / d;
        double t2 = t * t, t3 = t2 * t;
        return (2 * t3 - 3 * t2 + 1) * c.F[(size_t)i] + (t3 - 2 * t2 + t) * d * c.f[(size_t)i]
             + (-2 * t3 + 3 * t2) * c.F[(size_t)i + 1] + (t3 - t2) * d * c.f[(size_t)i + 1];
    }
    static double herm(const Curve& c, double h, double h0, double step, int n) {
        int i = std::clamp((int)std::floor((h - h0) / step), 0, n - 1);
        return hermAt(c, i, h);
    }
    static double integ(int k, double a, double b) {   // Gauss-Legendre, 5 points on 8 pieces
        static const double X[5] = {-0.9061798459386640, -0.5384693101056831, 0.0, 0.5384693101056831, 0.9061798459386640};
        static const double W[5] = {0.2369268850561891, 0.4786286704993665, 0.5688888888888889, 0.4786286704993665, 0.2369268850561891};
        double s = 0, d = (b - a) / 8.0;
        for (int p = 0; p < 8; ++p) {
            double m = a + (p + 0.5) * d;
            for (int j = 0; j < 5; ++j) s += W[j] * wtCurve(k, m + 0.5 * d * X[j]);
        }
        return s * 0.5 * d;
    }
    WtBank() {
        for (int k = 0; k < WT_N; ++k) {
            Curve& c = cv[k];
            c.per = wtPeriodic(k);
            if (c.per) {
                for (int j = 0; j <= PN; ++j) c.h.push_back(-1.0 + 4.0 * j / PN);
            } else {
                for (int j = 0; j <= S - 2; ++j) {
                    double s = -1.0 + 2.0 * (j + 1) / S;
                    c.h.push_back(s / (1.0 - std::fabs(s)));
                }
            }
            size_t n = c.h.size();
            c.f.resize(n); c.F.resize(n);
            for (size_t j = 0; j < n; ++j) c.f[j] = wtCurve(k, c.h[j]);
            // from the node nearest 0, both ways
            size_t z = 0;
            for (size_t j = 0; j < n; ++j) if (std::fabs(c.h[j]) < std::fabs(c.h[z])) z = j;
            c.F[z] = integ(k, 0.0, c.h[z]);
            for (size_t j = z + 1; j < n; ++j) c.F[j] = c.F[j - 1] + integ(k, c.h[j - 1], c.h[j]);
            for (size_t j = z; j-- > 0;) c.F[j] = c.F[j + 1] - integ(k, c.h[j], c.h[j + 1]);
            if (c.per) c.period = c.F[n - 1] - c.F[0];
        }
    }
};

}  // namespace lbx
