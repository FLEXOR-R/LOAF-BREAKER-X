// LOAF BREAKER X: the break player. A break is a stereo loop with its tempo; it is cut on an even grid into 16th slices.
// Each step plays a slice from its start at the tempo's speed (the break stays on the beat whatever the tempo): the
// loop's own slice, another one, or a rest. Two voices cross-fade 3 ms at every new slice, so a cut never clicks. Cubic
// (Hermite) interpolation; played faster than its own rate, a gentle lowpass keeps what would fold back out.
#pragma once
#include "Dsp.h"
#include <string>
#include <vector>

namespace lbx {

struct Break {
    std::string name;
    float bpm = 170;
    int bars = 2;
    float rate = 44100;   // the file's
    std::vector<float> l, r;
    int slices() const { return bars * 16; }
    int len() const { return (int)l.size(); }
    float sliceStart(int s) const { return (float)len() * (float)s / (float)slices(); }
    // the level brought to about -14 dB RMS, so every break sits alike
    void normalize() {
        double e = 0;
        for (size_t i = 0; i < l.size(); ++i) e += 0.5 * ((double)l[i] * l[i] + (double)r[i] * r[i]);
        float rms = (float)std::sqrt(e / std::max<size_t>(1, l.size()));
        if (rms < 1e-6f) return;
        float g = 0.2f / rms;
        for (size_t i = 0; i < l.size(); ++i) { l[i] *= g; r[i] *= g; }
    }
};

class BreakPlayer {
public:
    void prepare(float sampleRate) { fs = sampleRate; v[0].on = v[1].on = false; aa.reset(); aaR.reset(); aaCut = 0; }
    void setBreak(const Break* b) { br = b; v[0].on = v[1].on = false; }
    const Break* get() const { return br; }
    // where in the break the voice playing is, 0..1 (the screen's playhead), or -1
    float position() const { const Voice& c = v[cur]; return br && c.on && br->len() ? c.pos / (float)br->len() : -1.0f; }
    int sliceSounding() const { return v[cur].on ? v[cur].slice : -1; }
    // the speed: the tempo over the break's, times the file's rate over ours, times the pitch
    void setSpeed(float tempo, float pitchSemis) {
        if (!br) return;
        speed = tempo / br->bpm * br->rate / fs * semis(pitchSemis);
        float cut = speed > 1.0f ? 0.45f * fs / speed : 0.49f * fs;   // what folds back past Nyquist, cut before it
        if (std::fabs(cut - aaCut) > 1.0f) {
            aaCut = cut;
            aa.set(fs, std::min(cut, 0.49f * fs), 0.707f);
            aaR.set(fs, std::min(cut, 0.49f * fs), 0.707f);
        }
    }
    // starts slice s from frac of its length (0 its start)
    void play(int s, float frac = 0.0f) {
        if (!br || br->len() == 0) return;
        s = ((s % br->slices()) + br->slices()) % br->slices();
        Voice& o = v[cur];
        if (o.on) { o.fade = 1.0f; o.fading = true; }
        cur ^= 1;
        Voice& n = v[cur];
        float st = br->sliceStart(s), w = br->sliceStart(s + 1) - st;
        n.on = true; n.fading = false; n.fade = 0; n.slice = s; n.pos = st + frac * w; n.in = 0;
    }
    void stop() { for (Voice& x : v) if (x.on) { x.fade = 1.0f; x.fading = true; } }
    // adds into l, r
    void render(float* l, float* r, int n, float gain) {
        if (!br || br->len() == 0) return;
        for (int i = 0; i < n; ++i) {
            float a = 0, b = 0;
            for (Voice& x : v) {
                if (!x.on) continue;
                float g = 1.0f;
                if (x.fading) {
                    x.fade -= 1.0f / (0.003f * fs);
                    if (x.fade <= 0) { x.on = false; continue; }
                    g = x.fade;
                } else if (x.in < 1.0f) {
                    x.in = std::min(1.0f, x.in + 1.0f / (0.001f * fs));
                    g = x.in;
                }
                float sl, sr;
                read(x.pos, sl, sr);
                a += sl * g; b += sr * g;
                x.pos += speed;
                if (x.pos >= br->len()) x.pos -= br->len();   // runs on round the loop until the next step
            }
            float lo, bp, hi, lo2, bp2, hi2;
            aa.run(a, lo, bp, hi);
            aaR.run(b, lo2, bp2, hi2);
            l[i] += lo * gain; r[i] += lo2 * gain;
        }
    }

private:
    struct Voice { bool on = false, fading = false; float pos = 0, fade = 0, in = 0; int slice = 0; };
    void read(float pos, float& sl, float& sr) const {
        int n = br->len(), i = (int)pos;
        float f = pos - (float)i;
        auto at = [&](const std::vector<float>& d, int k) { k %= n; if (k < 0) k += n; return d[(size_t)k]; };
        auto herm = [&](const std::vector<float>& d) {
            float xm = at(d, i - 1), x0 = at(d, i), x1 = at(d, i + 1), x2 = at(d, i + 2);
            float c1 = 0.5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2 * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm) + 1.5f * (x0 - x1);
            return ((c3 * f + c2) * f + c1) * f + x0;
        };
        sl = herm(br->l); sr = herm(br->r);
    }
    const Break* br = nullptr;
    float fs = 44100, speed = 1, aaCut = 0;
    Voice v[2];
    int cur = 0;
    Svf aa, aaR;
};

}  // namespace lbx
