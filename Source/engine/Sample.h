// LOAF BREAKER X: a sample in memory (an imported kick, snare, hat, clap: one-shots) and what plays it. The plugin keeps
// every sample it loaded alive for the session; the engine only ever holds a pointer handed over between blocks.
#pragma once
#include "Dsp.h"
#include <string>
#include <vector>

namespace lbx {

struct SampleData {
    std::string name;
    float rate = 44100;
    std::vector<float> l, r;
    int len() const { return (int)l.size(); }
    // linear interpolation (a one-shot read forward, at most an octave up: its images stay low)
    void at(float pos, float& a, float& b) const {
        int i = (int)pos;
        if (i < 0 || i + 1 >= len()) { a = b = 0; return; }
        float f = pos - (float)i;
        a = l[(size_t)i] + f * (l[(size_t)i + 1] - l[(size_t)i]);
        b = r[(size_t)i] + f * (r[(size_t)i + 1] - r[(size_t)i]);
    }
    // the level brought to a peak of 0.9
    void normalize() {
        float pk = 0;
        for (size_t i = 0; i < l.size(); ++i) pk = std::max(pk, std::max(std::fabs(l[i]), std::fabs(r[i])));
        if (pk < 1e-6f) return;
        float g = 0.9f / pk;
        for (size_t i = 0; i < l.size(); ++i) { l[i] *= g; r[i] *= g; }
    }
};

// one voice of a one-shot: pitch, a decay over it, a tone (left of the middle a lowpass, right a highpass)
class OneShot {
public:
    void prepare(float sampleRate) { fs = sampleRate; on = false; }
    void set(float tuneSemis, float decay, float tone) {
        speed = semis(tuneSemis);
        // decay 0..1: 50 ms .. 2 s, the top the whole sample
        tau = decay >= 0.99f ? 0.0f : 0.05f * std::pow(40.0f, decay);
        if (std::fabs(tone - toneSet) > 1e-4f) {
            toneSet = tone;
            if (tone < 0.48f) { lp = true; hp = false; flt.lowpass(fs, 400.0f * std::pow(50.0f, tone / 0.48f), 0.707f); }
            else if (tone > 0.52f) { hp = true; lp = false; flt.highpass(fs, 20.0f * std::pow(100.0f, (tone - 0.52f) / 0.48f), 0.707f); }
            else lp = hp = false;
            fltR = flt;
        }
    }
    void trigger(const SampleData* s, float vel) {
        if (!s || !s->len()) return;
        carry = last; carryK = 1.0f;
        smp = s; pos = 0; t = 0; g = vel; on = true;
        flt.reset(); fltR.reset();
    }
    bool active() const { return on || carryK > 0; }
    // adds into a, b (one sample)
    void tick(float& a, float& b) {
        float c = 0;
        if (carryK > 0) { c = carry * carryK; carryK -= 1.0f / (0.002f * fs); }
        if (!on) { a += c; b += c; last = c; return; }
        float x, y;
        smp->at(pos, x, y);
        pos += speed * smp->rate / fs;
        float e = tau > 0 ? std::exp(-t / (tau * fs)) : 1.0f;
        t += 1;
        if (pos >= smp->len() - 1 || (tau > 0 && e < 0.0001f)) on = false;
        // the last 2 ms of a sample cut by its decay fade out
        x *= e * g; y *= e * g;
        if (lp || hp) { x = flt.run(x); y = fltR.run(y); }
        a += x + c; b += y + c;
        last = 0.5f * (x + y);
    }

private:
    const SampleData* smp = nullptr;
    float fs = 44100, pos = 0, t = 0, g = 1, speed = 1, tau = 0, toneSet = -1, last = 0, carry = 0, carryK = 0;
    bool on = false, lp = false, hp = false;
    Biquad flt, fltR;
};

}  // namespace lbx
