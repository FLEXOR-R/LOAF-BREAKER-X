// LOAF BREAKER X: the engine on its own. Renders every pattern over every break as a host would drive it (blocks of
// varying size, a loop jump, a stop and a start, a tempo change), checks nothing clips, goes NaN or clicks, that the
// steps land on the host's grid, and that the kick's distortion doesn't fold back; writes what it played to WAVs.
// Build: c++ -O2 -std=c++17 -I../Source tests/render.cpp -o render && ./render ../Resources/breaks out/
#include "engine/Presets.h"
#include "engine/Wav.h"
#include <memory>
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

// what lies between the harmonics of f0 from lo to hi Hz, relative to the whole, in dB: a harmonic folded back past
// Nyquist lands between them (f0 must not divide the oversampled rate, or the folded ones land on harmonics). A 4-term
// Blackman-Harris window, sidelobes -92 dB; bins within 6 of a harmonic are its own. Above 16 kHz is the decimation
// filter's own band, below 100 Hz the DC blocker settling: neither is heard as aliasing.
static float inharmonicDb(const std::vector<float>& x, int fs, float f0, float lo = 100.0f, float hi = 16000.0f) {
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
        if (std::fabs(f - h) > 6 * bin && f >= lo && f <= hi) off += e;
    }
    return (float)(10 * std::log10(off / std::max(tot, 1e-30) + 1e-30));
}

static std::vector<float> run(Engine& e, Transport tr, int fs, int total, int blk = 256) {
    std::vector<float> L;
    for (int done = 0; done < total; done += blk) {
        std::vector<float> l((size_t)blk), r((size_t)blk);
        e.process(l.data(), r.data(), blk, tr);
        L.insert(L.end(), l.begin(), l.end());
        if (tr.hostPlaying) tr.ppq += blk * tr.bpm / 60.0 / fs;
    }
    return L;
}
// onsets: samples where the level jumps from quiet
static int onsets(const std::vector<float>& x, size_t a, size_t b, float thr) {
    int n = 0;
    float env = 0;
    bool armed = true;   // armed again once the level has fallen
    for (size_t i = a; i < b && i < x.size(); ++i) {
        float v = std::fabs(x[i]);
        env = std::max(v, env * 0.99f);
        if (armed && v > thr) { ++n; armed = false; }
        if (env < thr * 0.3f) armed = true;
    }
    return n;
}

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : "Resources/breaks", out = argc > 2 ? argv[2] : "";
    static Break br[6];
    int nb = 0;
    for (int i = 0; i < 6; ++i) if (loadBreak(dir, i, br[i])) { br[i].analyse(); ++nb; }
    CHECK(nb == 6, "breaks read: %d of 6", nb);
    // the Slice Map of each: K S H a slice
    for (int i = 0; i < nb; ++i) {
        std::string m;
        int nk = 0, ns = 0, nh = 0;
        for (int k = 0; k < br[i].slices(); ++k) {
            uint8_t r = br[i].roles[(size_t)k];
            m += r & R_S ? 'S' : r & R_K ? 'K' : r & R_H ? 'h' : '.';
            nk += (r & R_K) != 0; ns += (r & R_S) != 0; nh += (r & R_H) != 0;
        }
        std::printf("slice map b%d  %s\n", i, m.c_str());
        CHECK(nk && ns && nh, "b%d: a role missing", i);
    }
    const int fs = 48000;
    auto e = std::make_unique<Engine>();
    e->prepare(fs, 1024);
    static Pattern P[kPatterns];
    defaultPatterns(P);
    for (int i = 0; i < kPatterns; ++i) CHECK(e->queue.push(i, P[i]), "the queue refused pattern %d", i);
    int nk;
    const KickPreset* K = kickPresets(nk);

    for (int pat = 0; pat < 12; ++pat) {
        Break& b = br[pat % nb];
        e->wantBreak.store(&b);
        e->setKick(K[pat % nk].p);
        MixParams m; m.tempo = 172; m.swing = pat == 3 ? 0.4f : 0.0f; m.brkFilter = pat == 5 ? -0.4f : 0.0f;
        e->setMix(m);
        e->nextPattern.store(pat);
        std::vector<float> L, R;
        Transport tr; tr.hostPlaying = true; tr.bpm = 172; tr.ppq = 0;
        int total = fs * 12, done = 0, blk = 0, jumps = 0;
        while (done < total) {
            int n = std::min(64 + (blk * 97) % 900, total - done);   // blocks of uneven sizes, as hosts give
            if (done > fs * 4 && jumps == 0) { tr.ppq = 1.0; ++jumps; }        // the host loops back
            tr.hostPlaying = !(done > fs * 7 && done < fs * 7.3);              // a stop
            if (done > fs * 9) tr.bpm = 200;                                   // a tempo change
            std::vector<float> l((size_t)n), r((size_t)n);
            e->process(l.data(), r.data(), n, tr);
            L.insert(L.end(), l.begin(), l.end()); R.insert(R.end(), r.begin(), r.end());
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
        CHECK(pk <= 1.0f && pk > 0.05f, "pattern %d: peak %.3f", pat, pk);
        std::printf("pattern %2d %-10s over b%d kick %-9s: peak %.2f, largest step %.3f\n", pat + 1, P[pat].name,
                    pat % nb, K[pat % nk].name, pk, jump);
        if (!out.empty()) writeWav(out + "/pattern" + std::to_string(pat + 1) + ".wav", L, R, fs);
    }

    KickParams dry; dry.click = 0; dry.drive = 0; dry.disto = 0; dry.punch = 0; dry.decayMs = 30; dry.tune = 60; dry.drop = 0;
    MixParams quiet; quiet.duck = 0;
    Transport host; host.hostPlaying = true; host.bpm = 170; host.ppq = 0;
    double per = fs * 60.0 / 170.0 / 4.0;   // samples a 16th

    // the grid: a kick on every step, the host at 170 from ppq 0; each kick within a sample of its step
    {
        auto g = std::make_unique<Engine>(); g->prepare(fs, 512);
        Pattern p; lane(p, L_BREAK, "________________________________"); lane(p, L_KICK, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
        g->queue.push(0, p); g->setKick(dry); g->setMix(quiet);
        std::vector<float> L = run(*g, host, fs, fs * 2, 300);
        int bad = 0;
        for (int k = 1; k < 20; ++k) {
            int at = (int)std::ceil(k * per);
            float before = 0, after = 0;
            for (int i = at - 10; i < at - 2; ++i) before = std::max(before, std::fabs(L[(size_t)i]));
            for (int i = at; i < at + 60; ++i) after = std::max(after, std::fabs(L[(size_t)i]));
            if (!(after > 0.05f && before < after * 0.2f)) ++bad;
        }
        CHECK(bad == 0, "steps off the host's grid: %d of 19", bad);
    }
    // a ratchet: x4 on the first step, four kicks in that 16th
    {
        auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
        Pattern p; lane(p, L_BREAK, "________________"); lane(p, L_KICK, "4...............");
        KickParams k = dry; k.decayMs = 8; k.tune = 400;
        g->queue.push(0, p); g->setKick(k); g->setMix(quiet);
        std::vector<float> L = run(*g, host, fs, (int)per * 3);
        int n = onsets(L, 0, (size_t)per, 0.05f);
        CHECK(n == 4, "a x4 ratchet gave %d hits", n);
    }
    // the polymeter: a kick lane of 3 steps in a pattern of 16: kicks on 0 3 6 9 12 15, then 16 (the pattern again)
    {
        auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
        Pattern p; for (int l = 0; l < L_N; ++l) p.len[l] = 16;
        lane(p, L_BREAK, "________________"); lane(p, L_KICK, "x..");
        KickParams k = dry; k.decayMs = 8; k.tune = 400;
        g->queue.push(0, p); g->setKick(k); g->setMix(quiet);
        std::vector<float> L = run(*g, host, fs, (int)(per * 18));
        int n = onsets(L, 0, (size_t)(per * 17.5), 0.05f);
        CHECK(n == 7, "a 3-step lane in 16 steps gave %d kicks (7 wanted)", n);
    }
    // B.SNARE: a snare of the break; the break's snare slices only
    {
        auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
        Pattern p; lane(p, L_BREAK, "________________"); lane(p, L_BS, "....x...........");
        g->queue.push(0, p); g->wantBreak.store(&br[0]); g->setMix(quiet);
        std::vector<float> L = run(*g, host, fs, (int)(per * 6));
        float before = 0, after = 0;
        for (size_t i = 0; i < (size_t)(per * 4) - 200; ++i) before = std::max(before, std::fabs(L[i]));
        for (size_t i = (size_t)(per * 4); i < (size_t)(per * 5); ++i) after = std::max(after, std::fabs(L[i]));
        CHECK(before < 0.01f && after > 0.05f, "B.SNARE: before %.3f, its step %.3f", before, after);
    }
    // samples: a snare imported (a 1 kHz burst) plays instead of the synthesis; a kick sample alone (BODY 0)
    {
        SampleData sd; sd.rate = 44100; sd.l.resize(4410); sd.r.resize(4410);
        for (int i = 0; i < 4410; ++i) sd.l[(size_t)i] = sd.r[(size_t)i] = 0.8f * std::sin(2 * kPi * 1000.0f * i / 44100.0f) * (1.0f - i / 4410.0f);
        auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
        Pattern p; lane(p, L_BREAK, "________________"); lane(p, L_SNARE, "x...............");
        g->queue.push(0, p); g->wantSample[1].store(&sd); g->setMix(quiet);
        std::vector<float> L = run(*g, host, fs, (int)(per * 2));
        std::vector<float> w(L.begin() + 200, L.begin() + 200 + 2048);
        float db = inharmonicDb(w, fs, 1000.0f);
        CHECK(db < -30.0f, "the snare sample isn't what plays (%.1f dB besides 1 kHz)", db);
        KickParams k = dry; k.body = 0; k.smpLevel = 1;
        auto h = std::make_unique<Engine>(); h->prepare(fs, 256);
        Pattern q; lane(q, L_BREAK, "________________"); lane(q, L_KICK, "x...............");
        h->queue.push(0, q); h->wantSample[0].store(&sd); h->setKick(k); h->setMix(quiet);
        std::vector<float> M = run(*h, host, fs, (int)(per * 2));
        float pk = 0; for (float v : M) pk = std::max(pk, std::fabs(v));
        CHECK(pk > 0.05f, "the kick sample is silent");
    }

    // aliasing: a kick pushed to the maximum at a high pitch (297.3 Hz: its harmonics reach the top and past it), every
    // shape; between its harmonics, in what is heard (100 Hz - 16 kHz). Without the anti-aliasing, for comparison.
    {
        static const char* TN[DT_N] = {"CLIP", "TANH", "FOLD", "RECT", "TUBE", "CRUSH"};
        std::vector<float> sine(8192);
        for (size_t i = 0; i < sine.size(); ++i) sine[i] = std::sin(2 * kPi * 297.3f * (float)i / fs);
        std::printf("aliasing, a 297.3 Hz kick at full DRIVE and DISTO, between its harmonics, 100 Hz - 16 kHz (the measure's floor %.1f dB):\n",
                    inharmonicDb(sine, fs, 297.3f));
        for (int t = 0; t < DT_N; ++t) {
            float db[2];
            for (int a = 0; a < 2; ++a) {
                Kick k; k.prepare(fs);
                KickParams kp; kp.tune = 297.3f; kp.drop = 0; kp.decayMs = 3000; kp.drive = 1; kp.disto = 1; kp.type = t;
                kp.tone = 1; kp.click = 0; kp.punch = 0;
                k.adaa = a == 1;
                k.setParams(kp); k.trigger(1);
                std::vector<float> x((size_t)fs / 2, 0.0f);
                k.render(x.data(), (int)x.size());
                db[a] = inharmonicDb(std::vector<float>(x.begin() + 8000, x.begin() + 8000 + 8192), fs, 297.3f);
            }
            std::printf("  %-5s %.1f dB  (without its anti-aliasing %.1f dB)\n", TN[t], db[1], db[0]);
            CHECK(db[1] < -70.0f, "kick %s folds back: %.1f dB between its harmonics", TN[t], db[1]);
        }
    }

    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
