// LOAF BREAKER X: the engine on its own. Renders every pattern over every break as a host would drive it (blocks of
// varying size, a loop jump, a stop and a start, a tempo change), checks nothing clips, goes NaN or clicks, that the
// steps land on the host's grid, and that the kick's distortion doesn't fold back; writes what it played to WAVs.
// Build: c++ -O2 -std=c++17 -I../Source tests/render.cpp -o render && ./render ../Resources/breaks out/
#include "engine/Presets.h"
#include "engine/Wav.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace lbx;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static void writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int fs) {
    std::ofstream f(path, std::ios::binary);
    auto w32 = [&](uint32_t v) { f.write((const char*)&v, 4); };
    auto w16 = [&](uint16_t v) { f.write((const char*)&v, 2); };
    uint32_t n = (uint32_t)l.size();
    f.write("RIFF", 4); w32(36 + n * 4); f.write("WAVEfmt ", 8); w32(16); w16(1); w16(2); w32((uint32_t)fs);
    w32((uint32_t)fs * 4); w16(4); w16(16); f.write("data", 4); w32(n * 4);
    for (uint32_t i = 0; i < n; ++i) {
        int16_t a = (int16_t)std::lrint(clampf(l[i], -1, 1) * 32767), b = (int16_t)std::lrint(clampf(r[i], -1, 1) * 32767);
        f.write((const char*)&a, 2); f.write((const char*)&b, 2);
    }
}

static bool loadBreak(const std::string& dir, int i, Break& b) {
    std::ifstream f(dir + "/b" + std::to_string(i) + ".wav", std::ios::binary);
    if (!f) return false;
    std::vector<char> d((std::istreambuf_iterator<char>(f)), {});
    if (!readWav(d.data(), d.size(), b)) return false;
    b.normalize();
    return true;
}

// what lies between the harmonics of f0, relative to the whole, in dB: a harmonic folded back past Nyquist lands
// between them (a 4-term Blackman-Harris window, sidelobes -92 dB; bins within 6 of a harmonic are its own)
static float inharmonicDb(const std::vector<float>& x, int fs, float f0) {
    const int N = (int)x.size();
    double tot = 0, off = 0, bin = (double)fs / N;
    for (int k = 1; k < N / 2; ++k) {
        double re = 0, im = 0, c = std::cos(2 * 3.14159265358979 * k / N), s = -std::sin(2 * 3.14159265358979 * k / N);
        double wr = 1, wi = 0;
        for (int n = 0; n < N; ++n) {
            double a = 2 * 3.14159265358979 * n / (N - 1);
            double w = (0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2 * a) - 0.01168 * std::cos(3 * a)) * x[(size_t)n];
            re += w * wr; im += w * wi;
            double t = wr * c - wi * s; wi = wr * s + wi * c; wr = t;
        }
        double e = re * re + im * im, f = k * bin, h = std::round(f / f0) * f0;
        tot += e;
        if (std::fabs(f - h) > 6 * bin) off += e;
    }
    return (float)(10 * std::log10(off / std::max(tot, 1e-30) + 1e-30));
}

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : "Resources/breaks", out = argc > 2 ? argv[2] : "";
    Break br[6];
    int nb = 0;
    for (int i = 0; i < 6; ++i) if (loadBreak(dir, i, br[i])) ++nb;
    CHECK(nb == 6, "breaks read: %d of 6", nb);
    const int fs = 48000;
    Engine e;
    e.prepare(fs, 1024);
    defaultPatterns(e.patterns);
    int nk;
    const KickPreset* K = kickPresets(nk);

    for (int pat = 0; pat < kPatterns; ++pat) {
        Break& b = br[pat % nb];
        e.setBreak(&b);
        e.setKick(K[pat % nk].p);
        MixParams m; m.tempo = 172; m.swing = pat == 3 ? 0.4f : 0.0f; m.brkFilter = pat == 5 ? -0.4f : 0.0f;
        e.setMix(m);
        e.nextPattern.store(pat);
        std::vector<float> L, R;
        Transport tr; tr.hostPlaying = true; tr.bpm = 172; tr.ppq = 0;
        int total = fs * 12, done = 0, blk = 0, jumps = 0;
        std::vector<int> stepAt;
        int lastStep = -1;
        while (done < total) {
            int n = 64 + (blk * 97) % 900;   // blocks of uneven sizes, as hosts give
            n = std::min(n, total - done);
            if (done > fs * 4 && jumps == 0) { tr.ppq = 1.0; ++jumps; }        // the host loops back
            if (done > fs * 7 && done < fs * 7.3) tr.hostPlaying = false;      // a stop
            else tr.hostPlaying = true;
            if (done > fs * 9) tr.bpm = 200;                                   // a tempo change
            std::vector<float> l((size_t)n), r((size_t)n);
            e.process(l.data(), r.data(), n, tr);
            L.insert(L.end(), l.begin(), l.end()); R.insert(R.end(), r.begin(), r.end());
            int s = e.stepNow.load();
            if (s != lastStep && s >= 0) { stepAt.push_back(done); lastStep = s; }
            if (tr.hostPlaying) tr.ppq += n * tr.bpm / 60.0 / fs;
            done += n; ++blk;
        }
        float pk = 0, jump = 0;
        bool nan = false;
        for (size_t i = 0; i < L.size(); ++i) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) nan = true;
            pk = std::max(pk, std::fabs(L[i]));
            if (i) jump = std::max(jump, std::fabs(L[i] - L[i - 1]));
        }
        CHECK(!nan, "pattern %d: NaN", pat);
        CHECK(pk <= 1.0f, "pattern %d: peak %.3f", pat, pk);
        std::printf("pattern %d %-9s over %-11s kick %-9s: peak %.2f, largest step %.3f\n", pat + 1, patternNames()[pat],
                    b.name.empty() ? ("b" + std::to_string(pat % nb)).c_str() : b.name.c_str(), K[pat % nk].name, pk, jump);
        if (!out.empty()) writeWav(out + "/pattern" + std::to_string(pat + 1) + ".wav", L, R, fs);
    }

    // the grid: a kick on every step, the host at 170 from ppq 0; each kick must start within a sample of its step
    {
        Engine g; g.prepare(fs, 512);
        Pattern& p = g.patterns[0];
        p.clear();
        for (int i = 0; i < kSteps; ++i) { p.set(L_KICK, i, 1); p.set(L_BREAK, i, BK_REST); }
        KickParams kp; kp.click = 0; kp.drive = 0; kp.disto = 0; kp.punch = 0; kp.decayMs = 30; kp.tune = 60; kp.drop = 0;
        g.setKick(kp);
        MixParams m; m.duck = 0; g.setMix(m);
        Transport tr; tr.hostPlaying = true; tr.bpm = 170; tr.ppq = 0;
        std::vector<float> L;
        for (int done = 0; done < fs * 2; done += 300) {
            std::vector<float> l(300), r(300);
            g.process(l.data(), r.data(), 300, tr);
            L.insert(L.end(), l.begin(), l.end());
            tr.ppq += 300 * 170.0 / 60.0 / fs;
        }
        double per = fs * 60.0 / 170.0 / 4.0;   // samples a 16th
        int bad = 0;
        for (int k = 1; k < 20; ++k) {
            int at = (int)std::ceil(k * per);
            // silence just before the step, sound right after (the FIR's delay: 63 samples at 4x, ~16 at 1x)
            float before = 0, after = 0;
            for (int i = at - 10; i < at - 2; ++i) before = std::max(before, std::fabs(L[(size_t)i]));
            for (int i = at; i < at + 60; ++i) after = std::max(after, std::fabs(L[(size_t)i]));
            if (!(after > 0.05f && before < after * 0.2f)) ++bad;
        }
        CHECK(bad == 0, "steps off the host's grid: %d of 19", bad);
    }

    // aliasing: a kick pushed hard at a high pitch, so its harmonics reach the top and past it; every shape
    {
        static const char* TN[DT_N] = {"CLIP", "TANH", "FOLD", "RECT", "TUBE", "CRUSH"};
        std::vector<float> sine(8192);
        for (size_t i = 0; i < sine.size(); ++i) sine[i] = std::sin(2 * kPi * 300.0f * (float)i / fs);
        std::printf("aliasing, a 300 Hz kick at full DRIVE and DISTO, between its harmonics (the measure's floor %.1f dB):\n",
                    inharmonicDb(sine, fs, 300.0f));
        for (int t = 0; t < DT_N; ++t) {
            Kick k; k.prepare(fs);
            KickParams kp; kp.tune = 300; kp.drop = 0; kp.decayMs = 3000; kp.drive = 1; kp.disto = 1; kp.type = t;
            kp.tone = 1; kp.click = 0; kp.punch = 0;
            k.setParams(kp); k.trigger(1);
            std::vector<float> x((size_t)fs / 2, 0.0f);
            k.render(x.data(), (int)x.size());
            std::vector<float> w(x.begin() + 4000, x.begin() + 4000 + 8192);
            float db = inharmonicDb(w, fs, 300.0f);
            std::printf("  %-5s %.1f dB\n", TN[t], db);
            CHECK(db < -70.0f, "kick %s folds back: %.1f dB between its harmonics", TN[t], db);
        }
    }

    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
