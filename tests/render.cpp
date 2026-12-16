// LOAF BREAKER X: the engine on its own. Renders every pattern over every break as a host would drive it (blocks of
// varying size, a loop jump, a stop and a start, a tempo change), checks nothing clips, goes NaN or clicks, that the
// steps land on the host's grid, and that the kick's distortion doesn't fold back; writes what it played to WAVs.
// Build: c++ -O2 -std=c++17 -I../Source tests/render.cpp -o render && ./render ../Resources/breaks out/
#include "engine/Presets.h"
#include "engine/Wav.h"
#include "engine/Loudness.h"
#include "engine/Arp.h"
#include <memory>
#include <cstdio>
#include <functional>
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
            int at = (int)std::ceil(k * per) + g->latency() - Engine::kKickLag;   // (the kick's own filter delay is in the window)
            float before = 0, after = 0;
            for (int i = at - 10; i < at - 2; ++i) before = std::max(before, std::fabs(L[(size_t)i]));
            for (int i = at; i < at + 60; ++i) after = std::max(after, std::fabs(L[(size_t)i]));
            if (!(after > 0.05f && before < after * 0.2f)) ++bad;
        }
        CHECK(bad == 0, "steps off the host's grid: %d of 19", bad);
    }
    // a new slice never cuts one still sounding (the FM-1's rolls fix of 16 Dec 2026): on a break whose slices are each a
    // level of their own (0.05 + 0.01 a slice), three starts at the same sample (MIDI ONLY's notes together), one 0.5 ms
    // after another (its fade-in not done), one 1 ms after a stop (its fade-out under way): the sum moves no faster than
    // the fades themselves (at most 0.14 / 48 a sample here), never a step (0.03 to 0.08 before)
    {
        static Break dc;
        dc.name = "steps"; dc.bpm = 120; dc.bars = 2; dc.rate = (float)fs;
        dc.l.assign((size_t)fs * 4, 0.0f);
        for (size_t i = 0; i < dc.l.size(); ++i) dc.l[i] = 0.05f + 0.01f * (float)(i * 32 / dc.l.size());
        dc.r = dc.l;
        BreakPlayer p; p.prepare((float)fs); p.setBreak(&dc); p.setSpeed(120, 0);
        std::vector<float> l((size_t)fs / 2), r((size_t)fs / 2);
        int at = 0;
        auto go = [&](int n) { p.render(l.data() + at, r.data() + at, n, 1.0f); at += n; };
        p.play(0); go(2000);
        p.play(5); p.play(9); go(2000);             // together
        p.play(3); go(fs / 2000); p.play(4); go(2000);   // 0.5 ms apart
        p.stop(); go(fs / 1000); p.play(7); go(2000);    // 1 ms after a stop
        float jump = 0;
        int where = 0;
        for (int i = 1; i < at; ++i) if (std::fabs(l[(size_t)i] - l[(size_t)i - 1]) > jump) { jump = std::fabs(l[(size_t)i] - l[(size_t)i - 1]); where = i; }
        CHECK(jump < 0.005f, "a start cut a voice still sounding: a step of %.4f at sample %d", jump, where);
        std::printf("starts close together: largest step %.4f (the fades' own up to 0.003)\n", jump);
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

    // a break made of one tone: KEEP PITCH keeps it, REPITCH moves it with the tempo; sped up past Nyquist, nothing
    // folds back (a 15 kHz tone at twice its speed is 30 kHz: gone, not at 18)
    {
        auto toneBreak = [](float hz) {
            static Break t[2];
            Break& b = t[hz > 5000 ? 1 : 0];
            b = Break(); b.name = "TONE"; b.bpm = 135; b.bars = 2; b.rate = 44100;
            int n = (int)(44100 * 240.0 / 135.0 * 2 / 4);   // 2 bars at 135
            b.l.resize((size_t)n); b.r.resize((size_t)n);
            for (int i = 0; i < n; ++i) b.l[(size_t)i] = b.r[(size_t)i] = 0.5f * std::sin(2 * kPi * hz * (float)i / 44100.0f);
            b.analyse();
            return &b;
        };
        auto peakHz = [&](const std::vector<float>& x) {   // the loudest of a few candidate frequencies
            float best = 0, bf = 0;
            for (float f : {500.0f, 1000.0f, 2000.0f, 4000.0f}) {
                double re = 0, im = 0;
                for (size_t i = 0; i < x.size(); ++i) { re += x[i] * std::cos(2 * kPi * f * (float)i / fs); im += x[i] * std::sin(2 * kPi * f * (float)i / fs); }
                float m = (float)std::sqrt(re * re + im * im);
                if (m > best) { best = m; bf = f; }
            }
            return bf;
        };
        for (int keep = 0; keep < 2; ++keep) {
            auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
            Pattern p; lane(p, L_BREAK, "................................");
            g->queue.push(0, p); g->wantBreak.store(toneBreak(1000));
            MixParams m = quiet; m.brkKeep = keep == 1; g->setMix(m);
            Transport t2 = host; t2.bpm = 270;
            std::vector<float> L = run(*g, t2, fs, fs);
            float hz = peakHz(std::vector<float>(L.begin() + 4000, L.begin() + 12000));
            std::printf("a 1 kHz break at 135 played at 270, %s: %.0f Hz\n", keep ? "KEEP PITCH" : "REPITCH", hz);
            CHECK(hz == (keep ? 1000.0f : 2000.0f), "%s gave %.0f Hz", keep ? "KEEP PITCH" : "REPITCH", hz);
        }
        {
            auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
            Pattern p; lane(p, L_BREAK, "................................");
            g->queue.push(0, p); g->wantBreak.store(toneBreak(15000));
            g->setMix(quiet);
            Transport t2 = host; t2.bpm = 270;
            std::vector<float> L = run(*g, t2, fs, fs / 2);
            double e = 0; for (size_t i = 4000; i < L.size(); ++i) e += (double)L[i] * L[i];
            float db = (float)(10 * std::log10(e / (double)(L.size() - 4000) / (0.5 * 0.25 * 0.8 * 0.8) + 1e-30));
            std::printf("a 15 kHz break played twice as fast (30 kHz): what comes out %.1f dB\n", db);
            CHECK(db < -60.0f, "a break sped up past Nyquist folds back: %.1f dB", db);
        }
    }
    // the limiter: the master pushed 4x, the peak stays under the ceiling; the latency the host is told
    {
        auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
        g->queue.push(0, P[1]); g->wantBreak.store(&br[1]); g->setKick(K[1].p);
        MixParams m; m.master = 3.2f; g->setMix(m);
        std::vector<float> L = run(*g, host, fs, fs * 3);
        float pk = 0; for (float v : L) pk = std::max(pk, std::fabs(v));
        Loudness lm; lm.prepare(fs);
        std::vector<float> R2 = L;
        lm.run(L.data(), R2.data(), (int)L.size());
        std::printf("the master at 4x: peak %.3f, true peak %.2f dBTP, the limiter down to %.2f; latency %d samples\n", pk,
                    lm.truePeakDb(), g->limitGain.load(), g->latency());
        CHECK(pk <= 0.9661f, "the limiter let %.3f through", pk);
        CHECK(lm.truePeakDb() <= 0.0f, "the limiter let a true peak of %.2f dBTP through", lm.truePeakDb());
    }
    // outputs of their own: the break on its own, out of the main
    {
        auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
        Pattern p; lane(p, L_BREAK, "................................");
        g->queue.push(0, p); g->wantBreak.store(&br[0]); g->setMix(quiet);
        g->stemOn[2].store(true);
        std::vector<float> st[6];
        float mainPk = 0, stemPk = 0;
        Transport t2 = host;
        for (int b = 0; b < 100; ++b) {
            float l[256], r[256];
            for (auto& v : st) v.assign(256, 0.0f);
            float* sp[6] = {st[0].data(), st[1].data(), st[2].data(), st[3].data(), st[4].data(), st[5].data()};
            g->process(l, r, 256, t2, sp);
            for (int i = 0; i < 256; ++i) { mainPk = std::max(mainPk, std::fabs(l[i])); stemPk = std::max(stemPk, std::fabs(st[4][(size_t)i])); }
            t2.ppq += 256 * t2.bpm / 60.0 / fs;
        }
        CHECK(mainPk < 1e-4f && stemPk > 0.05f, "the break's own output: main %.4f, its own %.3f", mainPk, stemPk);
    }

    // CROSS: a kick under a break snare gives way to it (the kick on its own output, its first 25 ms)
    {
        auto kickEnergy = [&](float amt, bool withSnare, int xOn = XO_BREAK, int bmAct = BM_OFF, float bmSn = 0) {
            auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
            Pattern p; for (int l = 0; l < L_N; ++l) p.len[l] = 16;
            lane(p, L_BREAK, "________________"); lane(p, L_KICK, "x...............");
            if (withSnare) lane(p, L_BS, "x...............");
            g->queue.push(0, p); g->wantBreak.store(&br[0]);
            KickParams k = dry; k.decayMs = 300; g->setKick(k);
            MixParams m = quiet; m.crossAmt = amt; m.crossLen = 30; m.crossRet = 40; m.crossOn = xOn;
            m.bmActive = bmAct; m.bmSnare = bmSn; g->setMix(m);
            g->stemOn[0].store(true);
            Transport t2 = host;
            double e = 0;
            int lag = g->latency();
            for (int b = 0; b < 12; ++b) {
                float l[256], r[256];
                std::vector<float> st0(256), st1(256);
                float* sp[6] = {st0.data(), st1.data(), nullptr, nullptr, nullptr, nullptr};
                g->process(l, r, 256, t2, sp);
                for (int i = 0; i < 256; ++i) { int at = b * 256 + i - lag; if (at > 48 && at < (int)(0.025f * fs)) e += (double)st0[(size_t)i] * st0[(size_t)i]; }
                t2.ppq += 256 * t2.bpm / 60.0 / fs;
            }
            return std::make_pair(e, g->crossHits.load());
        };
        auto off = kickEnergy(0, true), on = kickEnergy(0.9f, true), alone = kickEnergy(0.9f, false);
        float db = (float)(10 * std::log10(on.first / off.first));
        std::printf("CROSS 90 %% under a break snare: the kick's attack %.1f dB (%d crossed); without a snare %.1f dB\n", db, on.second,
                    (float)(10 * std::log10(alone.first / off.first)));
        CHECK(db < -10.0f && on.second == 1, "CROSS didn't lower the kick (%.1f dB)", db);
        CHECK(std::fabs(10 * std::log10(alone.first / off.first)) < 0.5, "CROSS lowered a kick with no snare");
        // BRK MIX SNARE (the FM-1's BRK MIX): only the break's snares BREAK MIX raises (heard, its SNARE above 0 dB)
        int bmUp = kickEnergy(0.9f, true, XO_BRKMIX, BM_ALWAYS, 6).second, bm0 = kickEnergy(0.9f, true, XO_BRKMIX, BM_ALWAYS, 0).second,
            bmOff = kickEnergy(0.9f, true, XO_BRKMIX, BM_OFF, 6).second, bmKk = kickEnergy(0.9f, true, XO_BRKMIX, BM_NO_KICK, 6).second;
        std::printf("CROSS on BRK MIX SNARE: snare +6 dB %d crossed, 0 dB %d, BREAK MIX off %d, KICK KILLED with the kicks on %d\n",
                    bmUp, bm0, bmOff, bmKk);
        CHECK(bmUp == 1 && bm0 == 0 && bmOff == 0 && bmKk == 0, "CROSS's BRK MIX SNARE");
    }
    // the tail: CLEAN leaves a sine after TAIL AT, CHOP ends it, DIRTY bends it more as it goes; HARMONICS add the body's
    // 2nd. Measured as the share of the energy above 1.5 x the fundamental, in a window
    {
        auto run = [&](KickParams k, double from, double to, double& rms) {
            Kick kk; kk.prepare(fs); kk.setParams(k); kk.trigger(1);
            std::vector<float> x((size_t)(fs * (to + 0.05)), 0.0f);
            kk.render(x.data(), (int)x.size());
            size_t a0 = (size_t)(from * fs), a1 = (size_t)(to * fs);
            // the harmonics 2-12 against the fundamental (Goertzel under a Hann window)
            auto at = [&](double f) {
                double re = 0, im = 0;
                for (size_t i = a0; i < a1; ++i) {
                    double w = 0.5 - 0.5 * std::cos(2 * 3.14159265 * (double)(i - a0) / (double)(a1 - a0)), ph = 2 * 3.14159265 * f * (double)i / fs;
                    re += x[i] * w * std::cos(ph); im += x[i] * w * std::sin(ph);
                }
                return re * re + im * im;
            };
            double f1 = at(k.tune), hs = 0, et = 0;
            for (int n = 2; n <= 12; ++n) hs += at(k.tune * n);
            for (size_t i = a0; i < a1; ++i) et += (double)x[i] * x[i];
            rms = std::sqrt(et / (double)(a1 - a0));
            return 10 * std::log10(hs / (f1 + 1e-30) + 1e-30);
        };
        KickParams base; base.tune = 50; base.drop = 0; base.decayMs = 2000; base.drive = 0.8f; base.disto = 0.6f; base.click = 0; base.punch = 0;
        base.type = DT_TANH; base.tailAtMs = 150;
        double r1, r2, r3, r4;
        KickParams cl = base; cl.tailMode = TM_CLEAN;
        double classic = run(base, 0.3, 0.5, r1), clean = run(cl, 0.3, 0.5, r2);
        KickParams ch = base; ch.tailMode = TM_CHOP;
        run(ch, 0.25, 0.4, r3);
        run(base, 0.25, 0.4, r4);
        KickParams di = base; di.tailMode = TM_DIRTY; di.drive = 0.05f; di.disto = 0;
        double dEarly = run(di, 0.005, 0.05, r1), dLate = run(di, 0.3, 0.5, r2);
        KickParams h = base; h.drive = 0; h.disto = 0; h.harm[0] = 0.8f;
        KickParams h0 = h; h0.harm[0] = 0;
        double withH = run(h, 0.05, 0.3, r1), withoutH = run(h0, 0.05, 0.3, r2);
        std::printf("TAIL: CLEAN %.1f dB of harmonics (CLASSIC %.1f); CHOP leaves %.4f (CLASSIC %.3f); DIRTY %.1f -> %.1f dB; HARMONICS 2nd %.1f dB (none %.1f)\n",
                    clean, classic, r3, r4, dEarly, dLate, withH, withoutH);
        CHECK(clean < classic - 15, "CLEAN didn't clean the tail");
        CHECK(r3 < 0.001 && r4 > 0.05, "CHOP didn't end it");
        CHECK(dLate > dEarly + 3, "DIRTY didn't bend the tail more");
        CHECK(withH > withoutH + 15, "HARMONICS added nothing");
    }

    // BREAK MIX: the break's snares +12 dB (ALWAYS), its kicks untouched; KICK PLAYS does nothing once the kicks are
    // killed; ON 5+13 only the snares on the 5th and 13th 16ths; a level at its bottom silences its role
    {
        auto energy = [&](const char* bs, const char* bk, float snDb, int active, bool kill, float kDb = 0) {
            auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
            Pattern p; for (int l = 0; l < L_N; ++l) p.len[l] = 16;
            p.pick = PK_FIRST;
            lane(p, L_BREAK, "________________"); lane(p, L_BS, bs); lane(p, L_BK, bk);
            g->queue.push(0, p); g->wantBreak.store(&br[0]);
            MixParams m = quiet; m.master = 0.15f; m.bmSnare = snDb; m.bmKick = kDb; m.bmActive = active; g->setMix(m);   // (under the limiter)
            g->killKick.store(kill);
            std::vector<float> L = run(*g, host, fs, (int)(per * 16));
            double e = 0; for (size_t i = (size_t)(per * 0.5); i < L.size(); ++i) e += (double)L[i] * L[i];
            return e;
        };
        const char* sn = "....x.......x...";
        const char* none = "................";
        double flat = energy(sn, none, 0, BM_ALWAYS, false), up = energy(sn, none, 12, BM_ALWAYS, false);
        double kFlat = energy(none, "x...............", 0, BM_ALWAYS, false), kSn = energy(none, "x...............", 12, BM_ALWAYS, false);
        double killed = energy(sn, none, 12, BM_WITH_KICK, true), offSn = energy(sn, none, -30, BM_ALWAYS, false);
        double s513 = energy("....x...", none, 12, BM_ON_5_13, false), s6 = energy("......x.", none, 12, BM_ON_5_13, false);
        double s513f = energy("....x...", none, 0, BM_ON_5_13, false), s6f = energy("......x.", none, 0, BM_ON_5_13, false);
        auto db = [](double a, double b) { return (float)(10 * std::log10(a / b)); };
        std::printf("BREAK MIX: snares +12 dB heard %+.1f dB, a kick slice %+.1f dB; KICK PLAYS, kicks killed %+.1f dB; ON 5+13 the 5th %+.1f, the 7th %+.1f; off %s\n",
                    db(up, flat), db(kSn, kFlat), db(killed, flat), db(s513, s513f), db(s6, s6f), offSn < flat * 1e-4 ? "silent" : "heard");
        CHECK(std::fabs(db(up, flat) - 12) < 1.5f && std::fabs(db(kSn, kFlat)) < 0.3f, "BREAK MIX's snare level isn't its own");
        CHECK(std::fabs(db(killed, flat)) < 0.3f, "KICK PLAYS acted with the kicks killed");
        CHECK(db(s513, s513f) > 9 && std::fabs(db(s6, s6f)) < 0.3f, "ON 5+13 isn't on the 5th alone");
        CHECK(offSn < flat * 1e-4, "a level at its bottom didn't silence its role");
    }

    // the black keys, on a break made to read: 32 slices, each a ramp from k / 32 to (k + 1) / 32 (its value says where
    // the break is), at its own tempo and rate (speed 1)
    {
        static Break rb;
        rb.name = "RAMP"; rb.bpm = 120; rb.bars = 2; rb.rate = (float)fs;
        int L = (int)(fs * 4.0);
        rb.l.resize((size_t)L); rb.r.resize((size_t)L);
        for (int i = 0; i < L; ++i) rb.l[(size_t)i] = rb.r[(size_t)i] = 0.5f * (float)i / (float)L;
        rb.roles.fill(0);
        Transport h120 = host; h120.bpm = 120;
        double p16 = fs * 60.0 / 120.0 / 4.0;
        ChaosParams chp;   // CHAOS for runLive (off)
        bool chKey = false;
        std::function<void(MixParams&)> mixSet;   // more settings for runLive
        const Break* splitB = nullptr;            // SPLIT's B for runLive
        int liveSteps = 32;                       // how long runLive plays
        auto runLive = [&](const char* brkLane, uint32_t mask, int fromStep, int toStep, std::vector<float>& out, const char* kickLane = nullptr) {
            auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
            Pattern p; for (int l = 0; l < L_N; ++l) p.len[l] = 32;
            lane(p, L_BREAK, brkLane);
            if (kickLane) lane(p, L_KICK, kickLane);
            g->queue.push(0, p); g->wantBreak.store(&rb); g->patB[0].store(splitB);
            KickParams k = dry; k.decayMs = 8; k.tune = 400; g->setKick(k);
            MixParams m = quiet; m.master = 0.5f; m.duck = 0; m.chaos = chp; m.chaosOnKey = chKey;
            if (mixSet) mixSet(m);
            g->setMix(m);
            Transport t = h120;
            out.clear();
            for (int b = 0; b < (int)(p16 * liveSteps / 256); ++b) {
                double st = (double)(b * 256) / p16;
                g->liveUi.store(st >= fromStep && st < toStep ? mask : 0u);
                float l[256], r[256];
                g->process(l, r, 256, t);
                out.insert(out.end(), l, l + 256);
                t.ppq += 256 * 120.0 / 60.0 / fs;
            }
            return g->latency();
        };
        const char* loop = "................................";
        std::vector<float> ref, x;
        int lat = runLive(loop, 0, 0, 0, ref);
        // where the break is at step s (+ frac of it), as the output's value says, in slices
        auto at = [&](const std::vector<float>& o, double st) {
            size_t i = (size_t)(st * p16) + (size_t)lat;
            return i < o.size() ? o[i] : 0.0f;
        };
        float unit = at(ref, 4.5) / 4.5f;   // a slice's worth
        auto where = [&](const std::vector<float>& o, double st) { return at(o, st) / unit; };
        runLive(loop, pfBit(PF_REV), 4, 8, x);
        bool rev = where(x, 5.2) > where(x, 5.8) && where(ref, 5.2) < where(ref, 5.8);
        runLive(loop, pfBit(PF_HLF), 8, 16, x);
        float half = where(x, 15.5);   // from 8 at half speed: about 11.75 (16 steps would be 15.5)
        runLive(loop, pfBit(PF_FRZ), 8, 16, x);
        float f1 = where(x, 10.3), f2 = where(x, 14.3);
        runLive(loop, pfBit(PF_VNL), 8, 16, x);
        float v1 = where(x, 12.5), v2 = where(x, 15.5);
        runLive(loop, pfBit(PF_GAT), 0, 32, x);
        float gOpen = where(x, 6.25), gShut = std::fabs(at(x, 6.8));
        runLive(loop, pfBit(PF_RND), 0, 32, x);
        int moved = 0;
        for (int st = 1; st < 31; ++st) moved += std::fabs(where(x, st + 0.5) - (st + 0.5f)) > 1.0f;
        std::printf("black keys: REV %s; HLF after 8 steps at %.2f slices (from 8); FRZ %.2f then %.2f; VNL %.2f then %.2f; GAT open %.2f, shut %.4f; RND moved %d of 30 steps\n",
                    rev ? "turned round" : "NOT reversed", half, f1, f2, v1, v2, gOpen, gShut, moved);
        CHECK(rev, "REV didn't reverse the slices");
        CHECK(std::fabs(half - 11.75f) < 0.6f, "HALF SPEED isn't half (%.2f)", half);
        CHECK(std::fabs(f1 - f2) < 0.6f && f1 > 7.5f && f1 < 9.0f, "FREEZE didn't hold (%.2f, %.2f)", f1, f2);
        CHECK(v1 < 12.0f && std::fabs(v2 - v1) < 0.3f, "VINYL didn't stop the break (%.2f, %.2f)", v1, v2);
        CHECK(std::fabs(gOpen - 6.25f) < 0.3f && gShut < 0.002f, "GATE isn't open then shut");
        CHECK(moved > 15, "RANDOM moved only %d steps", moved);
        // DUB: one slice, then rests: its echo 3/16 later, only with DUB held as it played
        runLive("q_______________________________", 0, 0, 0, ref);
        runLive("q_______________________________", pfBit(PF_DUB), 0, 2, x);
        float e0 = std::fabs(at(ref, 3.5)), e1 = std::fabs(at(x, 3.5));
        std::printf("DUB: 3/16 after a slice, without %.4f, with %.3f\n", e0, e1);
        CHECK(e0 < 0.001f && e1 > 0.01f, "DUB threw nothing");
        // the rolls' START: R16 pressed at 5.3; NEXT 16TH from 6, NEXT BEAT from 8 (the slice before ringing on till then),
        // NOW at once (slice 5 again from its start)
        auto rollFrom = [&](int rs, std::vector<float>& o) { mixSet = [rs](MixParams& m) { m.rollStart = rs; }; runLive(loop, pfBit(PF_R16), 5.3, 12, o); mixSet = nullptr; };
        rollFrom(RS_GRID, x);
        float g7 = where(x, 7.5);
        rollFrom(RS_BEAT, x);
        float b6 = where(x, 6.5), b9 = where(x, 9.5);
        rollFrom(RS_NOW, x);
        float n55 = where(x, 5.8);
        std::printf("roll START: NEXT 16TH at 7.5 plays %.2f; NEXT BEAT at 6.5 %.2f, at 9.5 %.2f; NOW at 5.8 %.2f\n", g7, b6, b9, n55);
        CHECK(std::fabs(g7 - 6.5f) < 0.3f && std::fabs(b6 - 6.5f) < 0.3f && std::fabs(b9 - 8.5f) < 0.3f && std::fabs(n55 - 5.5f) < 0.35f, "the rolls' START");
        // KILL BREAK as a FADE: going down over a quarter bar, the break running on underneath; CUT: silent, then from the grid
        mixSet = [](MixParams& m) { m.kbrMode = KB_FADE; };
        runLive(loop, pfBit(PF_KBR), 8, 16, x);
        mixSet = nullptr;
        float fHalf = where(x, 9.0) / 9.0f, fGone = std::fabs(at(x, 13.0)), fBack = where(x, 16.5);
        runLive(loop, pfBit(PF_KBR), 8, 16, x);
        float cGone = std::fabs(at(x, 8.5));
        std::printf("KBR FADE: at 9 %.2f of the level, at 13 %.4f, let go at 16.5 the break at %.2f; CUT at 8.5 %.4f\n", fHalf, fGone, fBack, cGone);
        CHECK(fHalf > 0.3f && fHalf < 0.95f && fGone < 1e-4f && std::fabs(fBack - 16.5f) < 0.3f && cGone < 1e-4f, "KILL BREAK's modes");
        // KIL's LINK: a reverb on the break off while the kicks are killed (OFF WHILE KILLED), on only then (ON WHILE KILLED)
        auto linked = [&](int mode, std::vector<float>& o) {
            mixSet = [mode](MixParams& m) { m.fx[0].type = FX_REVERB; m.fx[0].target = FT_BREAK; m.fx[0].mix = 0.6f; m.kilLink = 1; m.kilLinkMode = mode; };
            runLive(loop, pfBit(PF_KIL), 8, 16, o);
            mixSet = nullptr;
        };
        runLive(loop, 0, 0, 0, ref);
        auto diffAt = [&](const std::vector<float>& o, double st) { double d = 0; size_t a = (size_t)(st * p16) + (size_t)lat; for (size_t i = a; i < a + 500; ++i) d += std::fabs(o[i] - ref[i]); return d / 500; };
        linked(0, x);
        double off12 = diffAt(x, 12.5), off20 = diffAt(x, 20.5);
        linked(1, x);
        double on4 = diffAt(x, 4.5), on12 = diffAt(x, 12.5);
        std::printf("KIL LINK: a reverb off while killed: %.5f (killed) %.4f (not); on only then: %.5f (not) %.4f (killed)\n", off12, off20, on4, on12);
        CHECK(off12 < 1e-6 && off20 > 1e-3 && on4 < 1e-6 && on12 > 1e-3, "KIL's LINK");
        // BUILD and DROP: armed at 18, the build bar 3 (32-47) on slice 0: 1/8 rolls, then 1/16, then 1/32; a 1/8 GAP; the
        // DROP at 48 on the same pattern from its start
        {
            liveSteps = 52;
            mixSet = [](MixParams& m) { m.buildBars = 1; m.buildStyle = BS_ROLLS; m.buildGap = 2; m.buildAfter = 0; };
            runLive(loop, pfBit(PF_BLD), 18, 19, x);
            mixSet = nullptr;
            float pre = where(x, 20.5), r8 = where(x, 34.5), r8b = where(x, 36.5), r32 = where(x, 44.25), gap = std::fabs(at(x, 46.5)),
                  d1 = where(x, 48.5), d2 = where(x, 50.5);
            runLive(loop, 0, 0, 0, ref);
            float n48 = where(ref, 48.5);
            liveSteps = 32;
            std::printf("BUILD: before %.2f; the 1/8 rolls %.2f %.2f; the 1/32 %.2f; the GAP %.4f; the DROP %.2f %.2f (without it %.2f)\n",
                        pre, r8, r8b, r32, gap, d1, d2, n48);
            CHECK(std::fabs(pre - 20.5f) < 0.3f && std::fabs(r8 - 0.5f) < 0.3f && std::fabs(r8b - 0.5f) < 0.3f && std::fabs(r32 - 0.25f) < 0.2f &&
                  gap < 1e-3f && std::fabs(d1 - 0.5f) < 0.3f && std::fabs(d2 - 2.5f) < 0.3f && std::fabs(n48 - 16.5f) < 0.3f, "BUILD and DROP");
        }
        // SHRED, every bar, its last quarter (steps 12-15, 28-31): STUTTER 1/32 on slice 12, REVERSE 15 14 13 12 turned round,
        // OCT UP twice as fast, TAPE STOP slowing to a halt; the rest of the bar as it is
        {
            auto shred = [&](int mv, std::vector<float>& o) {
                mixSet = [mv](MixParams& m) { m.shredMove = mv; m.shredEvery = 1; m.shredLen = 0; };
                runLive(loop, 0, 0, 0, o);
                mixSet = nullptr;
            };
            shred(SH_STUTTER, x);
            float st0 = where(x, 10.5), st1 = where(x, 13.25), st2 = where(x, 14.75);
            shred(SH_REVERSE, x);
            float rv0 = where(x, 12.25), rv1 = where(x, 15.25);
            shred(SH_OCT, x);
            float oc = where(x, 13.25);
            shred(SH_TAPE, x);
            float tp1 = where(x, 13.0), tp2 = where(x, 15.9), tpBack = where(x, 16.5);
            std::printf("SHRED: STUTTER before %.2f, in %.2f %.2f; REVERSE %.2f %.2f; OCT UP %.2f; TAPE STOP %.2f %.2f, after %.2f\n", st0, st1, st2, rv0, rv1, oc, tp1, tp2, tpBack);
            CHECK(std::fabs(st0 - 10.5f) < 0.3f && std::fabs(st1 - 12.25f) < 0.2f && std::fabs(st2 - 12.25f) < 0.2f, "SHRED STUTTER");
            CHECK(std::fabs(rv0 - 15.75f) < 0.3f && std::fabs(rv1 - 12.75f) < 0.3f, "SHRED REVERSE");
            CHECK(std::fabs(oc - 13.5f) < 0.3f, "SHRED OCT UP");
            CHECK(tp1 < 13.2f && tp2 < 15.0f && std::fabs(tpBack - 16.5f) < 0.3f, "SHRED TAPE STOP");
        }
        // BREAK TIME: HALF a slice every other 16th at half speed, the lane in its own 16ths (step 4 slice 2); HALF FAST the
        // lane at the tempo, one step in two (step 4 slice 4, ringing on through 5)
        {
            auto bt = [&](int mode, std::vector<float>& o) { mixSet = [mode](MixParams& m) { m.breakTime = mode; }; runLive(loop, 0, 0, 0, o); mixSet = nullptr; };
            bt(1, x);
            float h45 = where(x, 4.5), h65 = where(x, 6.5);
            bt(2, x);
            float f45 = where(x, 4.5), f55 = where(x, 5.5);
            bt(3, x);
            float d425 = where(x, 4.25), d475 = where(x, 4.75), d1025 = where(x, 10.25);
            std::printf("BREAK TIME: HALF at 4.5 %.2f, 6.5 %.2f; HALF FAST at 4.5 %.2f, 5.5 %.2f; DOUBLE at 4.25 %.2f, 4.75 %.2f, 10.25 %.2f\n",
                        h45, h65, f45, f55, d425, d475, d1025);
            CHECK(std::fabs(h45 - 2.25f) < 0.2f && std::fabs(h65 - 3.25f) < 0.2f && std::fabs(f45 - 4.25f) < 0.2f && std::fabs(f55 - 4.75f) < 0.2f,
                  "BREAK TIME");
            // DOUBLE: the lane two steps a 16th at twice the speed (16th 4.25: step 8 half way, 4.75: step 9 half way)
            CHECK(std::fabs(d425 - 8.5f) < 0.2f && std::fabs(d475 - 9.5f) < 0.2f && std::fabs(d1025 - 20.5f) < 0.2f, "BREAK TIME DOUBLE");
        }
        // SPLIT: B a ramp going down (its value negative): bar 1 from A, bar 2 from B at B's own slices, a HOLD over the
        // switch B's slice; without B the bar A's
        {
            static Break rbB = rb;
            rbB.name = "RAMP B";
            for (size_t i = 0; i < rbB.l.size(); ++i) rbB.l[i] = rbB.r[i] = -rb.l[i];
            splitB = &rbB;
            runLive(loop, 0, 0, 0, x);
            float a5 = where(x, 5.5), b20 = where(x, 20.5), b31 = where(x, 31.5);
            runLive("a-------------------------------", 0, 0, 0, x);   // (slice 1, then HOLD all along)
            float h16 = where(x, 16.5);
            splitB = nullptr;
            runLive(loop, 0, 0, 0, x);
            float n20 = where(x, 20.5);
            // a pattern's own break: pattern 2 plays B (asked at step 4): at 31.5 still A's, at 32.5 B's own slice 0
            {
                auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
                Pattern p; for (int l = 0; l < L_N; ++l) p.len[l] = 32;
                lane(p, L_BREAK, loop);
                g->queue.push(0, p); g->queue.push(1, p);
                g->wantBreak.store(&rb); g->patA[1].store(&rbB);
                KickParams kq = dry; g->setKick(kq);
                MixParams m = quiet; m.master = 0.5f; m.duck = 0; g->setMix(m);
                Transport t = h120;
                std::vector<float> o;
                for (int blk = 0; blk < (int)(p16 * 40 / 256); ++blk) {
                    if (blk == (int)(p16 * 4 / 256)) g->nextPattern.store(1);
                    float l[256], r[256];
                    g->process(l, r, 256, t);
                    o.insert(o.end(), l, l + 256);
                    t.ppq += 256 * 120.0 / 60.0 / fs;
                }
                float a31 = where(o, 31.5), b32 = where(o, 32.5), b35 = where(o, 35.5);
                std::printf("a pattern's own break: at 31.5 %.2f (A), at 32.5 %.2f and 35.5 %.2f (B's own)\n", a31, b32, b35);
                CHECK(std::fabs(a31 - 31.5f) < 0.3f && std::fabs(b32 + 0.5f) < 0.3f && std::fabs(b35 + 3.5f) < 0.3f, "a pattern's own break");
            }
            std::printf("SPLIT: bar 1 A at 5.5 %.2f; bar 2 B at 20.5 %.2f, 31.5 %.2f; a HOLD over the switch %.2f; no B %.2f\n", a5, b20, b31, h16, n20);
            CHECK(std::fabs(a5 - 5.5f) < 0.3f && std::fabs(b20 + 20.5f) < 0.3f && std::fabs(b31 + 31.5f) < 0.3f && std::fabs(h16 + 16.5f) < 0.3f &&
                  std::fabs(n20 - 20.5f) < 0.3f, "SPLIT");
        }
        // the kicks: X2, X4, TRI on a pattern with one kick a bar
        auto kicks = [&](uint32_t mask) {
            std::vector<float> o;
            runLive("________________________________", mask, 0, 32, o, "x...............x...............");
            return onsets(o, 0, o.size(), 0.05f);
        };
        int k0 = kicks(0), kx2 = kicks(pfBit(PF_X2)), kx4 = kicks(pfBit(PF_X4)), ktri = kicks(pfBit(PF_TRI)), kkil = kicks(pfBit(PF_KIL));
        std::printf("kicks in 2 bars: %d, X2 %d, X4 %d, TRI %d, KIL %d\n", k0, kx2, kx4, ktri, kkil);
        CHECK(k0 == 2 && kx2 == 4 && kx4 == 32 && ktri == 24 && kkil == 0, "the kick keys miscount");
        // KIL MUTES (the FM-1's): KICKS the kicks alone (as ever), DRUMS the snare hat clap alone, ALL both; measured on the
        // kick's and the drums' own outputs, KIL held over the whole pattern
        {
            auto outs = [&](int what, bool held, double& ek, double& ed) {
                auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
                Pattern p; for (int l = 0; l < L_N; ++l) p.len[l] = 16;
                lane(p, L_BREAK, "________________"); lane(p, L_KICK, "x...x...x...x...");
                lane(p, L_SNARE, "....x.......x..."); lane(p, L_HAT, "..x...x...x...x."); lane(p, L_CLAP, "............x...");
                g->queue.push(0, p); g->wantBreak.store(&rb); g->setKick(dry);
                MixParams m = quiet; m.kilWhat = what; g->setMix(m);
                Transport t = h120;
                std::vector<float> st[6];
                ek = ed = 0;
                for (int b = 0; b < (int)(p16 * 16 / 256); ++b) {
                    g->liveUi.store(held ? pfBit(PF_KIL) : 0u);
                    float l[256], r[256];
                    for (auto& v : st) v.assign(256, 0.0f);
                    float* sp[6] = {st[0].data(), st[1].data(), st[2].data(), st[3].data(), st[4].data(), st[5].data()};
                    g->process(l, r, 256, t, sp);
                    for (int i = 0; i < 256; ++i) { ek += (double)st[0][(size_t)i] * st[0][(size_t)i]; ed += (double)st[2][(size_t)i] * st[2][(size_t)i]; }
                    t.ppq += 256 * 120.0 / 60.0 / fs;
                }
            };
            double k0e, d0e, kk, dk, kd, dd, ka, da;
            outs(KW_KICKS, false, k0e, d0e); outs(KW_KICKS, true, kk, dk); outs(KW_DRUMS, true, kd, dd); outs(KW_ALL, true, ka, da);
            std::printf("KIL MUTES (energy of the kick, the drums against without KIL): KICKS %.3f %.3f, DRUMS %.3f %.3f, ALL %.3f %.3f\n",
                        kk / k0e, dk / d0e, kd / k0e, dd / d0e, ka / k0e, da / d0e);
            CHECK(k0e > 0 && d0e > 0 && kk < k0e * 1e-4 && std::fabs(dk / d0e - 1) < 1e-6, "KIL MUTES KICKS isn't the kicks alone");
            CHECK(dd < d0e * 1e-4 && std::fabs(kd / k0e - 1) < 1e-6, "KIL MUTES DRUMS isn't the drums alone");
            CHECK(ka < k0e * 1e-4 && da < d0e * 1e-4, "KIL MUTES ALL left something");
        }

        // CHAOS on the ramp with roles (a kick every 4th slice, a snare 2 after, hats between): every step another slice of
        // its own role, as chaosAt says; TARGET SNARES the snares alone; the CHS key; the rolls; the same every loop
        for (int sl = 0; sl < 32; ++sl) rb.roles[(size_t)sl] = sl % 4 == 0 ? R_K : sl % 4 == 2 ? R_S : R_H;
        auto played = [&](const std::vector<float>& o, int st) { return (int)std::floor(where(o, st + 0.3) + 0.15f); };
        auto movedBy = [&](const std::vector<float>& o, bool& sameRole, bool& asSaid, const ChaosParams& c) {
            int n = 0; sameRole = asSaid = true;
            for (int st = 1; st < 31; ++st) {
                int got = played(o, st);
                if (got != st) ++n;
                if (got < 0 || got > 31 || rb.roles[(size_t)got] != rb.roles[(size_t)st]) sameRole = false;
                if (c.amount > 0 && got != chaosAt(c, rb.roles.data(), 32, st, st, 32, 0).slice) asSaid = false;
            }
            return n;
        };
        bool sr, as, sr2, as2;
        chp = ChaosParams(); chp.amount = 1; chp.rev = 0; chp.rolls = 0; chp.seed = 7;
        runLive(loop, 0, 0, 0, x);
        int cAll = movedBy(x, sr, as, chp);
        chp.target = CT_SNARES;
        runLive(loop, 0, 0, 0, x);
        int cSn = 0, cOther = 0;
        for (int st = 1; st < 31; ++st) (played(x, st) != st ? (st % 4 == 2 ? cSn : cOther) : cSn) += played(x, st) != st;
        movedBy(x, sr2, as2, chp);
        chp.target = CT_ALL;
        runLive(loop, pfBit(PF_CHS), 0, 32, x);   // ALWAYS: CHS mutes it
        int cMuted = movedBy(x, sr2, as2, chp);
        ChaosParams zero; zero.amount = 0; chp = zero;
        runLive(loop, pfBit(PF_CHS), 0, 32, x);   // AMOUNT 0: CHS plays it at 40 %
        int cKey = 0;
        for (int st = 1; st < 31; ++st) cKey += played(x, st) != st;
        chp.amount = 0.5f; chKey = true;
        runLive(loop, 0, 0, 32, x);               // ON THE KEY, not held: nothing
        int cKeyOff = 0;
        for (int st = 1; st < 31; ++st) cKeyOff += played(x, st) != st;
        chKey = false;
        // the rolls: a hat step twice (its slice again half way), a snare's three times
        chp = ChaosParams(); chp.amount = 1; chp.rev = 0; chp.rolls = 1; chp.target = CT_NO_KICK;
        runLive(loop, 0, 0, 0, x);
        ChaosHit hh = chaosAt(chp, rb.roles.data(), 32, 5, 5, 32, 0), hs = chaosAt(chp, rb.roles.data(), 32, 6, 6, 32, 0);
        float rh = where(x, 5.75) - (float)hh.slice, rs = where(x, 6.8) - (float)hs.slice;
        // the same every loop without EVOLVE, another with EVOLVE every loop
        ChaosParams ev; ev.amount = 0.6f; ev.seed = 3;
        int same = 0, diff = 0;
        for (int st = 0; st < 32; ++st) {
            same += chaosAt(ev, rb.roles.data(), 32, st, st, 32, chaosEpoch(ev, 0)).slice == chaosAt(ev, rb.roles.data(), 32, st, st, 32, chaosEpoch(ev, 5)).slice;
            ev.evolve = 1;
            diff += chaosAt(ev, rb.roles.data(), 32, st, st, 32, chaosEpoch(ev, 0)).slice != chaosAt(ev, rb.roles.data(), 32, st, st, 32, chaosEpoch(ev, 1)).slice;
            ev.evolve = 0;
        }
        std::printf("CHAOS: AMOUNT 100 moved %d of 30 steps (%s, %s); SNARES %d snares, %d others; CHS muting %d, CHS from 0 %d, ON KEY unheld %d;"
                    " a hat roll %.2f, a snare's %.2f; loops alike %d of 32, EVOLVE changed %d\n",
                    cAll, sr ? "each its role" : "ROLES MIXED", as ? "as drawn" : "NOT AS DRAWN", cSn, cOther, cMuted, cKey, cKeyOff, rh, rs, same, diff);
        CHECK(cAll >= 28 && sr && as, "CHAOS didn't swap within the roles as drawn");
        CHECK(cSn >= 6 && cOther == 0, "TARGET SNARES touched others (%d)", cOther);
        CHECK(cMuted == 0 && cKey >= 6 && cKeyOff == 0, "the CHS key isn't right");
        CHECK(hh.kind & CH_ROLL && hs.kind & CH_ROLL && hh.rat == 2 && hs.rat == 3 && std::fabs(rh - 0.25f) < 0.12f && std::fabs(rs - 0.13f) < 0.12f,
              "CHAOS's rolls (%.2f, %.2f)", rh, rs);
        CHECK(same == 32 && diff > 8, "CHAOS isn't the same every loop, or EVOLVE changes nothing");
        // the DUCK's SPARE: a kick on every step, the duck deep; SNARE spared: the snare slices whole, the hats ducked
        chp = ChaosParams();   // (CHAOS off again)
        auto duckRun = [&](int sp, std::vector<float>& o, int bmAct = BM_OFF) {
            mixSet = [sp, bmAct](MixParams& m) {
                m.duck = 0.9f; m.duckRelMs = 200; m.duckSpare = sp; m.kick = 0;
                m.bmActive = bmAct; m.bmSnare = 12; m.bmHat = 6; m.bmKick = 0;
            };
            runLive(loop, 0, 0, 0, o, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
            mixSet = nullptr;
        };
        duckRun(DS_OFF, x);
        float o6 = where(x, 6.5) / 6.5f, o5 = where(x, 5.5) / 5.5f, o4 = where(x, 4.5) / 4.5f;
        duckRun(DS_SNARE, x);
        float s6 = where(x, 6.5) / 6.5f, s5 = where(x, 5.5) / 5.5f;
        std::printf("DUCK SPARE: off, a snare slice at %.2f, a hat at %.2f; SNARE spared, the snare at %.2f, the hat at %.2f\n", o6, o5, s6, s5);
        CHECK(o6 < 0.6f && o5 < 0.6f && s6 > 0.97f && s5 < 0.6f, "the DUCK's SPARE");
        // RAISED (the FM-1's): each role spared as far as BREAK MIX raises it, its dB / 12: the snare at +12 whole, the
        // hat at +6 half, the kick at 0 dB ducked as OFF; BREAK MIX not heard: as OFF
        duckRun(DS_RAISED, x, BM_ALWAYS);
        float r6 = where(x, 6.5) / 6.5f / bmGain(12), r5 = where(x, 5.5) / 5.5f / bmGain(6), r4 = where(x, 4.5) / 4.5f;
        duckRun(DS_RAISED, x, BM_OFF);
        float n6 = where(x, 6.5) / 6.5f, n5 = where(x, 5.5) / 5.5f;
        std::printf("DUCK SPARE RAISED: the snare (+12) at %.2f, the hat (+6) at %.2f (half spared %.2f), the kick (0 dB) at %.2f"
                    " (off %.2f); BREAK MIX off, the snare at %.2f, the hat at %.2f\n", r6, r5, (1 + o5) / 2, r4, o4, n6, n5);
        CHECK(r6 > 0.97f && std::fabs(r5 - (1 + o5) / 2) < 0.08f && std::fabs(r4 - o4) < 0.02f && std::fabs(n6 - o6) < 0.02f &&
              std::fabs(n5 - o5) < 0.02f, "the DUCK's SPARE RAISED");
        rb.roles.fill(0);
    }

    // kick memories: pattern 2 plays M3 (a kick at 200 Hz), pattern 1 the knobs' (60 Hz); asked in pattern 1's second
    // bar, the first kick of pattern 2 is already M3's
    {
        auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
        Pattern a, b2;
        for (int l = 0; l < L_N; ++l) { a.len[l] = 16; b2.len[l] = 16; }
        lane(a, L_KICK, "x...x...x...x...");
        lane(b2, L_KICK, "x...x...x...x...");
        b2.kick = 3;
        g->queue.push(0, a); g->queue.push(1, b2);
        KickParams kk = dry; kk.decayMs = 60; kk.tune = 60; g->setKick(kk);
        KickParams km = kk; km.tune = 200;
        g->kickMems.push(2, km);
        MixParams m = quiet; m.brk = 0; m.drums = 0; g->setMix(m);
        Transport t = host; t.bpm = 120;
        std::vector<float> L;
        double p16 = fs * 60.0 / 120.0 / 4.0;
        for (int blk = 0; blk < (int)(p16 * 32 / 256) + 2; ++blk) {
            if (blk == (int)(p16 * 4 / 256)) g->nextPattern.store(1);
            float l[256], r[256];
            g->process(l, r, 256, t);
            L.insert(L.end(), l, l + 256);
            t.ppq += 256 * 120.0 / 60.0 / fs;
        }
        auto hzAt = [&](double step) {   // zero crossings over 15 ms from the hit (+ the latency)
            size_t a0 = (size_t)(step * p16) + (size_t)g->latency() + 200, z = a0 + (size_t)(0.015 * fs);
            int c = 0;
            for (size_t i = a0 + 1; i < z; ++i) c += (L[i - 1] < 0) != (L[i] < 0);
            return c / 2.0 / 0.015;
        };
        double h1 = hzAt(4), h2 = hzAt(16), h3 = hzAt(20);
        std::printf("kick memories: pattern 1's kick %.0f Hz, pattern 2's first %.0f Hz and next %.0f Hz (M3 at 200)\n", h1, h2, h3);
        CHECK(std::fabs(h1 - 60) < 15 && std::fabs(h2 - 200) < 30 && std::fabs(h3 - 200) < 30, "the pattern's kick memory");
    }

    // the ARP's keys on noise at 120 BPM (a bar 2 s): RISE takes the lows away over the bar and gives them back a quarter
    // bar after; DIVE the highs; RADIO both ends; PAN one side then the other; BOOM the lows up; all let go: untouched
    {
        double per = 120.0 / 60.0 * 4.0 / fs;
        Rng nz;
        size_t N = (size_t)fs * 4;
        std::vector<float> in(N);
        for (auto& v : in) v = 0.3f * nz.next();
        auto runArp = [&](int fx, double fromS, double toS, std::vector<float>& L, std::vector<float>& R) {
            ArpBank a; a.prepare(fs);
            L = in; R = in;
            for (size_t i = 0; i < N; i += 256) {
                int m = (int)std::min<size_t>(256, N - i);
                double t = (double)i / fs;
                a.run(L.data() + i, R.data() + i, m, t >= fromS && t < toS ? 1u << fx : 0u, per, (double)i * per);
            }
        };
        auto band = [&](const std::vector<float>& x, double t, float lo, float hi) {   // dB in a band, 100 ms from t
            Biquad a, b; a.highpass(fs, lo, 0.707); b.lowpass(fs, hi, 0.707);
            double e = 0; size_t s0 = (size_t)(t * fs), s1 = s0 + (size_t)(0.1 * fs);
            for (size_t i = s0 - 4000; i < s1; ++i) { float y = b.run(a.run(x[i])); if (i >= s0) e += (double)y * y; }
            return 10 * std::log10(e + 1e-30);
        };
        std::vector<float> L, R;
        runArp(AX_RISE, 0.1, 2.3, L, R);
        double riseLo = band(L, 2.1, 40, 150) - band(in, 2.1, 40, 150), riseBack = band(L, 3.2, 40, 150) - band(in, 3.2, 40, 150);
        bool riseClean = std::equal(L.begin() + (size_t)(3.5 * fs), L.end(), in.begin() + (size_t)(3.5 * fs));
        runArp(AX_DIVE, 0.1, 2.3, L, R);
        double diveHi = band(L, 2.1, 3000, 12000) - band(in, 2.1, 3000, 12000);
        runArp(AX_RADIO, 0.1, 2.3, L, R);
        double radLo = band(L, 1.0, 40, 150) - band(in, 1.0, 40, 150), radMid = band(L, 1.0, 1000, 1500) - band(in, 1.0, 1000, 1500);
        runArp(AX_PAN, 0.1, 2.3, L, R);
        double e1 = 0, e2 = 0;   // the left's level against the right's, half a cycle apart
        for (size_t i = (size_t)(1.0 * fs); i < (size_t)(1.0 * fs) + 1000; ++i) { e1 += L[i] * L[i] - R[i] * R[i]; }
        for (size_t i = (size_t)(1.125 * fs); i < (size_t)(1.125 * fs) + 1000; ++i) { e2 += L[i] * L[i] - R[i] * R[i]; }
        runArp(AX_BOOM, 0.1, 2.3, L, R);
        double boom = band(L, 1.0, 40, 90) - band(in, 1.0, 40, 90);
        runArp(AX_JET, 0.1, 2.3, L, R);
        bool jetMoves = std::fabs(band(L, 1.0, 1000, 8000) - band(in, 1.0, 1000, 8000)) > 0.3;
        std::printf("ARP keys: RISE the lows %.1f dB after a bar, %.1f dB once back, untouched after %s; DIVE the highs %.1f dB; RADIO lows %.1f, its band %.1f;"
                    " PAN %s; BOOM %+.1f dB; JET %s\n", riseLo, riseBack, riseClean ? "yes" : "NO", diveHi, radLo, radMid,
                    e1 * e2 < 0 ? "side to side" : "STILL", boom, jetMoves ? "sweeps" : "DOES NOTHING");
        CHECK(riseLo < -20 && std::fabs(riseBack) < 0.5 && riseClean, "RISE");
        CHECK(diveHi < -20, "DIVE");
        CHECK(radLo < -10 && radMid > -6, "RADIO");   // (its drive makes some lows of its own out of the noise)
        CHECK(e1 * e2 < 0, "PAN");
        CHECK(boom > 5, "BOOM");
        CHECK(jetMoves, "JET");
        // the six more: each changes the break; CHOP silent on each 32nd's second half; PUMP down at the beat; CRUSH and
        // DIST at 2x: a 1997.3 Hz sine through them, what lies between its harmonics
        runArp(AX_CHOP, 0.1, 2.3, L, R);
        double half32 = 60.0 / 120.0 / 8.0;   // a 32nd at 120 BPM
        float chOn = 0, chOff = 0;
        for (size_t i = (size_t)(1.0 * fs); i < (size_t)(1.0 * fs) + 200; ++i) chOn += std::fabs(L[i]);
        for (size_t i = (size_t)((1.0 + half32 + 0.004) * fs); i < (size_t)((1.0 + half32 + 0.004) * fs) + 200; ++i) chOff += std::fabs(L[i]);
        runArp(AX_PUMP, 0.1, 2.3, L, R);
        double pBeat = band(L, 1.0, 40, 16000) - band(in, 1.0, 40, 16000), pLate = band(L, 1.35, 40, 16000) - band(in, 1.35, 40, 16000);
        int moved6 = 0;
        for (int fx = AX_CRUSH; fx < AX_N; ++fx) { runArp(fx, 0.1, 2.3, L, R); double d = 0; for (size_t i = (size_t)fs; i < (size_t)fs + 4800; ++i) d += std::fabs(L[i] - in[i]); moved6 += d > 1.0; }
        auto sineThrough = [&](int fx) {
            ArpBank a; a.prepare(fs);
            std::vector<float> l((size_t)fs), r;
            for (size_t i = 0; i < l.size(); ++i) l[i] = 0.5f * std::sin(2 * kPi * 1997.3f * (float)i / fs);
            r = l;
            for (size_t i = 0; i < l.size(); i += 256) a.run(l.data() + i, r.data() + i, (int)std::min<size_t>(256, l.size() - i), 1u << fx, per, 0);
            return inharmonicDb(std::vector<float>(l.begin() + 20000, l.begin() + 20000 + 8192), fs, 1997.3f);
        };
        float aCrush = sineThrough(AX_CRUSH), aDist = sineThrough(AX_DIST);
        std::printf("ARP keys, six more: %d of 6 change the break; CHOP on %.1f off %.3f; PUMP at the beat %.1f dB, later %.1f; aliasing CRUSH %.1f dB, DIST %.1f dB\n",
                    moved6, chOn, chOff, pBeat, pLate, aCrush, aDist);
        CHECK(moved6 == 6 && chOff < 0.05f * chOn && pBeat < -6 && pLate > pBeat + 3, "the ARP's six more");
        CHECK(aCrush < -68 && aDist < -68, "CRUSH / DIST fold back");   // (at 4x: -70 and -72 here)
    }

    // DRUM FILTER: the hats on every step, the drums' lowpass far down takes them off (-20 dB or more), open as before
    {
        auto hats = [&](float df) {
            auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
            Pattern p; for (int l = 0; l < L_N; ++l) p.len[l] = 16;
            lane(p, L_BREAK, "________________"); lane(p, L_HAT, "xxxxxxxxxxxxxxxx");
            g->queue.push(0, p);
            MixParams m = quiet; m.kick = 0; m.brk = 0; m.drumFilter = df; g->setMix(m);
            Transport t = host;
            double e = 0;
            for (int b = 0; b < 400; ++b) {
                float l[256], r[256];
                g->process(l, r, 256, t);
                if (b > 50) for (int i = 0; i < 256; ++i) e += (double)l[i] * l[i];
                t.ppq += 256 * t.bpm / 60.0 / fs;
            }
            return 10 * std::log10(e + 1e-30);
        };
        double open = hats(0), low = hats(-0.9f);
        std::printf("DRUM FILTER: the hats %.1f dB down with the lowpass far down\n", open - low);
        CHECK(open - low > 20, "DRUM FILTER");
    }

    // the drum lab: each setting changes its drum; GATE silent past its time; at the defaults the drum as it was
    {
        auto drumOf = [&](int kind, std::function<void(DrumParams&)> set, bool open = false) {
            Drum d((DrumKind)kind); d.prepare(fs);
            DrumParams q; set(q); d.setParams(q); d.trigger(1.0f, open);
            std::vector<float> l((size_t)fs / 2, 0.0f), r((size_t)fs / 2, 0.0f);
            d.render(l.data(), r.data(), (int)l.size());
            return l;
        };
        int moved = 0, total = 0;
        bool gated = true;
        for (int kind = 0; kind < 3; ++kind) {
            auto ref = drumOf(kind, [](DrumParams&) {});
            for (auto set : std::vector<std::function<void(DrumParams&)>>{[](DrumParams& q) { q.snap = 0.8f; }, [](DrumParams& q) { q.shape = 0.1f; },
                                                                           [](DrumParams& q) { q.shape = 0.9f; }, [](DrumParams& q) { q.layer = 0.7f; }}) {
                auto x = drumOf(kind, set);
                double dd = 0, e = 0;
                for (size_t i = 0; i < x.size(); ++i) { dd += (x[i] - ref[i]) * (x[i] - ref[i]); e += ref[i] * ref[i]; }
                ++total; moved += 10 * std::log10(dd / e + 1e-30) > -20;
            }
            auto g = drumOf(kind, [](DrumParams& q) { q.gate = 0.1f; q.decay = 1; });
            size_t past = (size_t)((drumGateMs(0.1f) + 4) * 0.001f * fs);
            for (size_t i = past; i < g.size(); ++i) if (g[i] != 0.0f) { gated = false; break; }
        }
        std::printf("drum lab: %d of %d settings change their drum; GATE %s\n", moved, total, gated ? "silent past its time" : "LETS IT RING");
        CHECK(moved == total && gated, "the drum lab");
    }

    // the FX chain: each effect on its own (its figures), the slots' routing in the engine, nothing when empty
    {
        auto runFx = [&](FxSlot sl, const std::vector<float>& inL, const std::vector<float>& inR, std::vector<float>& oL, std::vector<float>& oR, double bpm = 120) {
            FxUnit u; u.prepare(fs); u.set(sl, bpm);
            oL = inL; oR = inR;
            for (size_t i = 0; i < oL.size(); i += 256) {
                int m = (int)std::min<size_t>(256, oL.size() - i);
                u.run(oL.data() + i, oR.data() + i, m);
            }
        };
        size_t N = (size_t)fs * 4;
        std::vector<float> imp(N, 0.0f), oL, oR;
        imp[100] = 1.0f;
        // REVERB: the tail falls 60 dB in SIZE's time (an impulse, its energy in 50 ms windows)
        FxSlot rvs; rvs.type = FX_REVERB; rvs.a = 0.45f; rvs.b = 0.2f; rvs.c = 0; rvs.mix = 1;
        runFx(rvs, imp, imp, oL, oR);
        auto win = [&](const std::vector<float>& x, double t) {
            double e = 0; size_t a = (size_t)(t * fs), z = a + (size_t)(0.05 * fs);
            for (size_t i = a; i < z && i < x.size(); ++i) e += (double)x[i] * x[i];
            return 10 * std::log10(e + 1e-30);
        };
        double t60 = reverbSecs(rvs.a), e1 = win(oL, 0.2), e2 = win(oL, 0.2 + t60 / 2);
        float drop = (float)(e1 - e2);   // over half its T60: about 30 dB
        // DELAY 1/8 at 120: the first echo 250 ms on the left, the next 500 ms on the right (ping-pong)
        FxSlot dls; dls.type = FX_DELAY; dls.a = 1.0f / 6.0f; dls.b = 0.5f; dls.c = 1; dls.mix = 1;
        runFx(dls, imp, imp, oL, oR);
        auto peakAt = [&](const std::vector<float>& x, double t) {
            float m = 0; size_t c = 100 + (size_t)(t * fs);
            for (size_t i = c - 40; i < c + 40; ++i) m = std::max(m, std::fabs(x[i]));
            return m;
        };
        float d1L = peakAt(oL, 0.25), d1R = peakAt(oR, 0.25), d2R = peakAt(oR, 0.5);
        // FILTER: 1 kHz cutoff, a 10 kHz sine 40 dB under, a 100 Hz one untouched
        auto sine = [&](float hz, float a) { std::vector<float> x(N / 4); for (size_t i = 0; i < x.size(); ++i) x[i] = a * std::sin(2 * kPi * hz * (float)i / fs); return x; };
        auto rmsOf = [](const std::vector<float>& x, size_t from) { double e = 0; for (size_t i = from; i < x.size(); ++i) e += (double)x[i] * x[i]; return (float)std::sqrt(e / (double)(x.size() - from)); };
        FxSlot fls; fls.type = FX_FILTER; fls.a = std::log(1000.0f / 20.0f) / std::log(1000.0f); fls.b = 0; fls.c = 0; fls.mix = 1;
        auto s10k = sine(10000, 0.5f), s100 = sine(100, 0.5f);
        runFx(fls, s10k, s10k, oL, oR);
        float f10k = 20 * std::log10(rmsOf(oL, 4000) / rmsOf(s10k, 4000));
        runFx(fls, s100, s100, oL, oR);
        float f100 = 20 * std::log10(rmsOf(oL, 4000) / rmsOf(s100, 4000));
        // COMP: -10 dB threshold, ratio 4, a sine peaking at 0 dB: 10 dB over, 7.5 taken, half of 7.5 made up: -3.75 dB
        FxSlot cps; cps.type = FX_COMP; cps.a = 0.25f; cps.b = std::sqrt(3.0f / 19.0f); cps.c = 0.2f; cps.mix = 1;
        auto s1k = sine(1000, 1.0f);
        runFx(cps, s1k, s1k, oL, oR);
        float cdb = 20 * std::log10(rmsOf(oL, oL.size() / 2) / rmsOf(s1k, oL.size() / 2));
        // every effect at its maximum, 10 s of noise: bounded, no NaN; MIX 0 the input untouched
        Rng nz; std::vector<float> noise((size_t)fs * 10); for (auto& v : noise) v = 0.5f * nz.next();
        bool bounded = true, untouched = true, changes = true;
        for (int t = FX_REVERB; t < FX_N; ++t) {
            FxSlot m; m.type = t; m.a = 1; m.b = 1; m.c = 1; m.mix = 1;
            runFx(m, noise, noise, oL, oR);
            for (size_t i = 0; i < oL.size(); ++i) if (!std::isfinite(oL[i]) || std::fabs(oL[i]) > 20 || std::fabs(oR[i]) > 20) { bounded = false; break; }
            FxSlot z = m; z.mix = 0;
            runFx(z, noise, noise, oL, oR);
            untouched = untouched && oL == noise && oR == noise;
            FxSlot h = m; h.a = h.b = h.c = 0.5f; h.mix = 0.5f;
            runFx(h, noise, noise, oL, oR);
            double d = 0; for (size_t i = 0; i < 48000; ++i) d += std::fabs(oL[i] - noise[i]);
            if (d < 1.0) { changes = false; std::printf("FAIL: %s changes nothing\n", fxName(t)); }
        }
        // the engine: a slot on the DRUMS leaves a break-only mix alone; on the BREAK it changes it; on the KICK the kick's
        // stem goes stereo; an empty slot or MIX 0, the mix as before
        auto mixRun = [&](std::function<void(MixParams&)> set, std::vector<float>& L, std::vector<float>& R, std::vector<float>* kickR = nullptr) {
            auto g = std::make_unique<Engine>(); g->prepare(fs, 256);
            static Pattern dp[kPatterns]; defaultPatterns(dp); Pattern p = dp[1];
            g->queue.push(0, p);
            Break* bb = new Break(); static std::vector<std::unique_ptr<Break>> keep; keep.emplace_back(bb);
            bb->name = "T"; bb->bpm = 120; bb->bars = 2; bb->rate = (float)fs;
            bb->l.assign((size_t)(fs * 4), 0.0f); for (size_t i = 0; i < bb->l.size(); ++i) bb->l[i] = 0.3f * std::sin(0.05f * (float)i) * ((i % 11025) < 2000 ? 1.0f : 0.2f);
            bb->r = bb->l; bb->roles.fill(0);
            g->wantBreak.store(bb);
            MixParams m = quiet; set(m); g->setMix(m);
            Transport t = host; t.bpm = 120;
            L.clear(); R.clear(); if (kickR) kickR->clear();
            std::vector<float> s0(256), s1(256), dmy(256);
            float* st[6] = {s0.data(), s1.data(), nullptr, nullptr, nullptr, nullptr};
            for (int b = 0; b < 400; ++b) {
                float l[256], r[256];
                g->process(l, r, 256, t, kickR ? st : nullptr);
                L.insert(L.end(), l, l + 256); R.insert(R.end(), r, r + 256);
                if (kickR) { kickR->insert(kickR->end(), s1.begin(), s1.end()); }
                t.ppq += 256 * 120.0 / 60.0 / fs;
            }
        };
        std::vector<float> aL, aR, bL, bR, kR1, kR2;
        auto brOnly = [](MixParams& m) { m.kick = 0; m.drums = 0; };
        mixRun(brOnly, aL, aR);
        mixRun([&](MixParams& m) { brOnly(m); m.fx[0].type = FX_REVERB; m.fx[0].target = FT_DRUMS; m.fx[0].mix = 1; }, bL, bR);
        bool drumsAlone = aL == bL && aR == bR;
        mixRun([&](MixParams& m) { brOnly(m); m.fx[2].type = FX_DELAY; m.fx[2].mix = 0; }, bL, bR);
        bool zeroSame = aL == bL && aR == bR;
        mixRun([&](MixParams& m) { brOnly(m); m.fx[1].type = FX_PHASER; m.fx[1].target = FT_BREAK; m.fx[1].mix = 1; }, bL, bR);
        bool breakMoved = aL != bL;
        mixRun([](MixParams&) {}, aL, aR, &kR1);
        mixRun([](MixParams& m) { m.fx[3].type = FX_CHORUS; m.fx[3].target = FT_KICK; m.fx[3].mix = 1; m.fx[3].c = 1; }, bL, bR, &kR2);
        double kdiff = 0; for (size_t i = 0; i < kR1.size(); ++i) kdiff += std::fabs(kR1[i] - kR2[i]);
        std::printf("FX: REVERB %.1f dB down over half its %.2f s; DELAY 1/8 echo L %.2f R %.3f, then R %.2f; FILTER 1 kHz: 10 kHz %.1f dB, 100 Hz %.2f dB;"
                    " COMP %.2f dB; at their maximum %s; MIX 0 %s; routing: DRUMS slot %s, MIX 0 %s, BREAK slot %s, KICK slot its right side %s\n",
                    drop, t60, d1L, d1R, d2R, f10k, f100, cdb, bounded ? "bounded" : "RUNS AWAY", untouched ? "untouched" : "CHANGED",
                    drumsAlone ? "leaves the break" : "TOUCHES THE BREAK", zeroSame ? "nothing" : "CHANGES", breakMoved ? "moves it" : "DOES NOTHING",
                    kdiff > 1 ? "moved" : "THE SAME");
        CHECK(std::fabs(drop - 30.0f) < 7.0f, "REVERB's decay isn't its SIZE (%.1f dB over half)", drop);
        CHECK(d1L > 0.2f && d1R < 0.01f && d2R > 0.1f, "DELAY isn't a ping-pong on the tempo");
        CHECK(f10k < -30.0f && std::fabs(f100) < 0.5f, "FILTER's cut is wrong");
        CHECK(std::fabs(cdb + 3.75f) < 1.0f, "COMP's gain %.2f dB (-3.75 wanted)", cdb);
        CHECK(bounded && untouched && changes, "an effect runs away, or MIX 0 changes the sound, or one does nothing");
        CHECK(drumsAlone && zeroSame && breakMoved && kdiff > 1, "the FX slots' routing");
    }

    // the curves on the screen are the filters heard: the PRE EQ's and the KICK EQ's at their own frequencies
    {
        Kick k; k.prepare(fs);
        KickParams q; q.eqMid = 9; q.eqMidHz = 340; q.eqMidQ = 4; q.postLow = 6; q.postLowHz = 80; q.postHigh = -8; q.postHighHz = 8000;
        k.setParams(q);
        std::printf("curves: PRE MID at 340 Hz %.2f dB, KICK EQ low at 30 Hz %.2f, high at 18 kHz %.2f\n", k.preEqDb(340), k.postEqDb(30), k.postEqDb(18000));
        CHECK(std::fabs(k.preEqDb(340) - 9) < 0.1 && std::fabs(k.postEqDb(30) - 6) < 0.6 && std::fabs(k.postEqDb(18000) + 8) < 0.8, "a curve isn't its filter");
    }

    // the loudness meter against the standard's own reference: a 1 kHz sine at -20 dBFS in both channels reads -20 LUFS
    // (momentary, short-term, integrated), its true peak -20 dBTP; an intersample peak shows above the samples
    {
        Loudness m; m.prepare(fs);
        std::vector<float> l((size_t)fs * 5), r;
        for (size_t i = 0; i < l.size(); ++i) l[i] = 0.1f * std::sin(2 * kPi * 1000.0f * (float)i / fs);
        r = l;
        m.run(l.data(), r.data(), (int)l.size());
        std::printf("loudness of a 1 kHz sine at -20 dBFS: M %.2f S %.2f I %.2f LUFS, TP %.2f dBTP\n", m.momentary, m.shortTerm, m.integrated, m.truePeakDb());
        CHECK(std::fabs(m.momentary + 20.0f) < 0.15f && std::fabs(m.integrated + 20.0f) < 0.15f, "the loudness reads %.2f / %.2f", m.momentary, m.integrated);
        Loudness t; t.prepare(fs);
        std::vector<float> q((size_t)fs);   // a sine at fs/4 sampled at 45 degrees: its samples at 0.707, its peak 1
        for (size_t i = 0; i < q.size(); ++i) q[i] = 0.5f * std::sin(2 * kPi * (float)i / 4.0f + 0.25f * kPi);
        t.run(q.data(), q.data(), (int)q.size());
        std::printf("a sine whose samples peak at %.2f dBFS: true peak %.2f dBTP\n", 20 * std::log10(0.5f * 0.7071f), t.truePeakDb());
        CHECK(t.truePeakDb() > -6.6f && t.truePeakDb() < -5.6f, "the true peak reads %.2f (about -6.0 wanted)", t.truePeakDb());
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
        // the WAVETABLE (the firmware's 0.9.129): each of the 36 curves at full DRIVE and DISTO. Measured on a long tail
        // (300 s): the steps of a staircase cross other harmonics as the 3 s tail falls, and that spread is the sound's
        // own, not a fold back (without the anti-aliasing the same curves measure -25 to -60 dB there)
        {
            float worst = -200; int wk = 0;
            for (int k = 0; k < WT_N; ++k) {
                Kick kw; kw.prepare(fs);
                KickParams kp; kp.tune = 297.3f; kp.drop = 0; kp.decayMs = 300000; kp.drive = 1; kp.disto = 1;
                kp.tone = 1; kp.click = 0; kp.punch = 0; kp.wtTable = k / WT_CURVES + 1; kp.wtPos = (float)(k % WT_CURVES);
                kw.setParams(kp); kw.trigger(1);
                std::vector<float> x((size_t)fs / 2, 0.0f);
                kw.render(x.data(), (int)x.size());
                float db = inharmonicDb(std::vector<float>(x.begin() + 8000, x.begin() + 8000 + 8192), fs, 297.3f);
                if (db > worst) { worst = db; wk = k; }
                CHECK(db < -70.0f, "wavetable %s %s folds back: %.1f dB between its harmonics", wtTableName(k / WT_CURVES), wtCurveName(k), db);
            }
            std::printf("  WAVETABLE, its 36 curves: the worst %.1f dB (%s %s)\n", worst, wtTableName(wk / WT_CURVES), wtCurveName(wk));
            // its integral: F's slope is f, everywhere
            const WtBank& wb = WtBank::get();
            double e = 0;
            for (int k = 0; k < WT_N; ++k)
                for (double h = -20; h < 20; h += 0.0137) e = std::max(e, std::fabs((wb.F(k, h + 1e-5) - wb.F(k, h - 1e-5)) / 2e-5 - wb.f(k, h)));
            CHECK(e < 1e-3, "the wavetable's integral: its slope is off its curve by %.2e", e);
            // SCAN: the place at the hit moves back to POSITION as the pitch falls; it sounds and stays bounded
            KickParams kp; kp.wtTable = 3; kp.wtPos = 1; kp.wtScan = 4; kp.drive = 1; kp.disto = 1;
            CHECK(std::fabs(Kick::wtPlace(kp, 0.0) - 5.0) < 1e-9 && std::fabs(Kick::wtPlace(kp, 2.0) - 1.0) < 1e-3, "SCAN's place over time");
            Kick ks; ks.prepare(fs); ks.setParams(kp); ks.trigger(1);
            std::vector<float> x((size_t)fs, 0.0f);
            ks.render(x.data(), (int)x.size());
            float pk = 0; bool fin = true;
            for (float v : x) { fin = fin && std::isfinite(v); pk = std::max(pk, std::fabs(v)); }
            CHECK(fin && pk > 0.1f && pk < 2.0f, "a scanned kick: peak %.2f", pk);
            // TABLE OFF: TYPE's shape, sample for sample
            KickParams a; a.wtPos = 5; a.wtScan = 3;
            KickParams b2 = a; b2.wtPos = 0; b2.wtScan = 0;
            Kick ka, kb; ka.prepare(fs); kb.prepare(fs); ka.setParams(a); kb.setParams(b2); ka.trigger(1); kb.trigger(1);
            std::vector<float> ya((size_t)fs / 4, 0.0f), yb((size_t)fs / 4, 0.0f);
            ka.render(ya.data(), (int)ya.size()); kb.render(yb.data(), (int)yb.size());
            CHECK(ya == yb, "the wavetable OFF changes the kick");
        }
        // SCREAM, each WRECK, MB DRIVE, at their maximum over TANH at full DRIVE and DISTO (RING at twice the pitch, SUB
        // measured on half of it: its own octave down)
        auto stage = [&](const char* name, std::function<void(KickParams&)> set, float f0) {
            Kick k; k.prepare(fs);
            KickParams kp; kp.tune = 297.3f; kp.drop = 0; kp.decayMs = 3000; kp.drive = 1; kp.disto = 1; kp.type = DT_TANH;
            kp.tone = 1; kp.click = 0; kp.punch = 0;
            set(kp);
            k.setParams(kp); k.trigger(1);
            std::vector<float> x((size_t)fs / 2, 0.0f);
            k.render(x.data(), (int)x.size());
            float db = inharmonicDb(std::vector<float>(x.begin() + 8000, x.begin() + 8000 + 8192), fs, f0);
            std::printf("  %-12s %.1f dB\n", name, db);
            CHECK(db < -70.0f, "kick %s folds back: %.1f dB between its harmonics", name, db);
        };
        stage("SCREAM", [](KickParams& q) { q.scream = 1; }, 297.3f);
        for (int w = WR_OCT; w < WR_N; ++w)
            stage((std::string("WRECK ") + wreckName(w)).c_str(), [w](KickParams& q) { q.wreck = w; q.wrAmt = 1; q.wrTone = w == WR_RING ? 1.0f / 3.0f : 1.0f; q.wrMix = 1; },
                  w == WR_SUB ? 297.3f / 2 : 297.3f);
        stage("MB DRIVE", [](KickParams& q) { q.mbLow = 1; q.mbMid = 1; q.mbHigh = 1; q.mbSplit = 150; }, 297.3f);
        stage("SYNTH SAW", [](KickParams& q) { q.synth = 1; q.synthTone = 1; q.synthShape = 0; q.synthMs = 3000; }, 297.3f);
        stage("SYNTH SQUARE", [](KickParams& q) { q.synth = 1; q.synthTone = 1; q.synthShape = 1; q.synthMs = 3000; q.synthOct = 1; }, 297.3f);
        // all of them off (or WRECK's MIX at 0) is the kick as before, sample for sample; each on changes it
        auto kickOf = [&](std::function<void(KickParams&)> set) {
            Kick k; k.prepare(fs);
            KickParams kp; set(kp); k.setParams(kp); k.trigger(1);
            std::vector<float> x((size_t)fs / 4, 0.0f);
            k.render(x.data(), (int)x.size());
            return x;
        };
        auto ref = kickOf([](KickParams&) {});
        auto off = kickOf([](KickParams& q) { q.wreck = WR_TAPE; q.wrMix = 0; q.scream = 0; q.mbLow = q.mbMid = q.mbHigh = 0; q.grit = 0; q.synth = 0; q.synthOct = 1; });
        int moved = 0;
        for (auto set : std::vector<std::function<void(KickParams&)>>{[](KickParams& q) { q.scream = 0.5f; }, [](KickParams& q) { q.wreck = WR_OCT; },
                                                                        [](KickParams& q) { q.wreck = WR_RING; }, [](KickParams& q) { q.wreck = WR_SUB; },
                                                                        [](KickParams& q) { q.wreck = WR_DIODE; }, [](KickParams& q) { q.wreck = WR_TAPE; },
                                                                        [](KickParams& q) { q.wreck = WR_BIAS; }, [](KickParams& q) { q.mbLow = 0.5f; },
                                                                        [](KickParams& q) { q.mbMid = 0.5f; }, [](KickParams& q) { q.mbHigh = 0.5f; },
                                                                        [](KickParams& q) { q.grit = 0.5f; }, [](KickParams& q) { q.synth = 0.5f; }}) {
            auto x = kickOf(set);
            double d = 0, e = 0;
            for (size_t i = 0; i < x.size(); ++i) { d += (x[i] - ref[i]) * (x[i] - ref[i]); e += ref[i] * ref[i]; }
            moved += 10 * std::log10(d / e + 1e-30) > -30;
        }
        std::printf("SCREAM, WRECK, MB DRIVE, GRIT, SYNTH: off as before %s; %d of 12 settings change the kick\n", off == ref ? "sample for sample" : "NOT THE SAME", moved);
        CHECK(off == ref && moved == 12, "SCREAM / WRECK / MB DRIVE off isn't the kick as before, or one does nothing");
    }

    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
