// LOAF BREAKER X: the FX chain (the FM-1's FX slots, rethought for the DAW). Four slots; each an effect and where it
// goes: the BREAK, the DRUMS, the KICK (it comes out stereo then) or the whole MIX before the limiter. Stereo, at the
// host's rate; every line allocated in prepare, nothing in the audio thread. A slot set to nothing, or its MIX at 0,
// leaves the sound as it was, sample for sample.
#pragma once
#include "Dsp.h"
#include <array>

namespace lbx {

enum FxType { FX_NONE, FX_REVERB, FX_DELAY, FX_FILTER, FX_PHASER, FX_CHORUS, FX_COMP, FX_N };
enum FxTarget { FT_BREAK, FT_DRUMS, FT_KICK, FT_MIX, FT_N };
inline const char* fxName(int i) {
    static const char* N[FX_N] = {"EMPTY", "REVERB", "DELAY", "FILTER", "PHASER", "CHORUS", "COMP"};
    return N[i < 0 || i >= FX_N ? 0 : i];
}
inline const char* fxTargetName(int i) {
    static const char* N[FT_N] = {"BREAK", "DRUMS", "KICK", "MIX"};
    return N[i < 0 || i >= FT_N ? 0 : i];
}
// each effect's three settings, as the window names them
inline const char* fxKnobName(int type, int k) {
    static const char* N[FX_N][3] = {{"-", "-", "-"},
                                     {"SIZE", "DAMP", "PRE-DELAY"},
                                     {"TIME", "FEEDBACK", "TONE"},
                                     {"CUTOFF", "RESO", "MOVE"},
                                     {"RATE", "DEPTH", "FEEDBACK"},
                                     {"RATE", "DEPTH", "WIDTH"},
                                     {"THRESHOLD", "RATIO", "RELEASE"}};
    return N[type < 0 || type >= FX_N ? 0 : type][k < 0 || k > 2 ? 0 : k];
}
// DELAY's times in 16ths
constexpr int kDelayTimes = 7;
inline float delay16(float a) { static const float T[kDelayTimes] = {1, 2, 3, 4, 6, 8, 12}; return T[std::min(kDelayTimes - 1, std::max(0, (int)(a * (kDelayTimes - 1) + 0.5f)))]; }
inline const char* delayName(float a) {
    static const char* N[kDelayTimes] = {"1/16", "1/8", "3/16", "1/4", "3/8", "1/2", "3/4"};
    return N[std::min(kDelayTimes - 1, std::max(0, (int)(a * (kDelayTimes - 1) + 0.5f)))];
}
// the figures behind the knobs (the window and the sound alike)
inline float reverbSecs(float a) { return 0.3f * std::pow(30.0f, a); }            // 0.3 - 9 s
inline float filterHz(float a) { return 20.0f * std::pow(1000.0f, a); }           // 20 Hz - 20 kHz
inline float compThreshDb(float a) { return -40.0f * a; }                         // 0 .. -40 dB
inline float compRatio(float a) { return 1.0f + 19.0f * a * a; }                  // 1 .. 20
inline float compReleaseMs(float a) { return 20.0f * std::pow(25.0f, a); }        // 20 - 500 ms
inline float modHz(float a) { return 0.05f * std::pow(100.0f, a); }               // 0.05 - 5 Hz

struct FxSlot {
    int type = FX_NONE, target = FT_BREAK;
    float a = 0.5f, b = 0.5f, c = 0.3f, mix = 0.35f;
};

// a delay line read anywhere (linear between samples)
struct Line {
    std::vector<float> d;
    int w = 0;
    void init(int n) { d.assign((size_t)std::max(4, n), 0.0f); w = 0; }
    void clear() { std::fill(d.begin(), d.end(), 0.0f); }
    void push(float x) { d[(size_t)w] = x; if (++w >= (int)d.size()) w = 0; }
    float at(float delay) const {   // delay in samples, >= 1
        int n = (int)d.size();
        float p = (float)w - delay;
        while (p < 0) p += (float)n;
        int i0 = (int)p, i1 = i0 + 1 >= n ? 0 : i0 + 1;
        float fr = p - (float)i0;
        return d[(size_t)i0] + fr * (d[(size_t)i1] - d[(size_t)i0]);
    }
    float tap(int delay) const { int i = w - delay; while (i < 0) i += (int)d.size(); return d[(size_t)i]; }
};

class FxUnit {
public:
    void prepare(float sampleRate) {
        fs = sampleRate;
        gK = 1.0f - std::exp(-1.0f / (0.01f * fs));
        float sc = fs / 48000.0f;
        static const int FDN[8] = {1427, 1723, 2011, 2347, 2671, 3023, 3359, 3733};
        for (int i = 0; i < 8; ++i) rv[i].init((int)(FDN[i] * sc * 1.6f) + 8);
        static const int AP[4] = {142, 107, 379, 277};
        for (int i = 0; i < 4; ++i) { apL[i].init((int)(AP[i] * sc) + 2); apR[i].init((int)(AP[i] * sc * 1.07f) + 2); }
        pre.init((int)(0.12f * fs) + 4);
        dlL.init((int)(2.0f * fs) + 4); dlR.init((int)(2.0f * fs) + 4);
        chL.init((int)(0.05f * fs) + 4); chR.init((int)(0.05f * fs) + 4);
        reset();
    }
    void reset() {
        for (auto& l : rv) l.clear();
        for (int i = 0; i < 4; ++i) { apL[i].clear(); apR[i].clear(); }
        pre.clear(); dlL.clear(); dlR.clear(); chL.clear(); chR.clear();
        for (auto& v : rvLp) v = 0;
        fbL = fbR = 0; env = 0; lfo = 0; lastType = -1;
        gNow = gTarget;
        for (int i = 0; i < 6; ++i) phL[i] = phR[i] = 0;
        fL.reset(); fR.reset(); dtL.reset(); dtR.reset();
    }
    // the slot's settings for this block; a new effect starts clean
    void set(const FxSlot& s, double bpm) {
        if (s.type != lastType) { reset(); lastType = s.type; }
        slot = s;
        bpmNow = bpm > 20 ? bpm : 170.0;
        on = s.type > FX_NONE && s.type < FX_N && s.mix > 1e-4f;
        switch (s.type) {
        case FX_REVERB: {
            float t60 = reverbSecs(s.a);
            for (int i = 0; i < 8; ++i) rvG[i] = std::pow(10.0f, -3.0f * (float)rv[i].d.size() / 1.6f / (t60 * fs));
            rvDamp = 0.05f + 0.85f * s.b;
            break;
        }
        case FX_DELAY: {
            float hz = 800.0f * std::pow(20.0f, s.c);
            dtL.lowpass(fs, hz, 0.707); dtR.lowpass(fs, hz, 0.707);
            break;
        }
        default: break;
        }
    }
    bool active() const { return on && (gNow > 0.0f || gTarget > 0.0f); }
    // KIL's LINK: the slot faded out (0) or back (1) over 10 ms
    void setGate(float g) { gTarget = g; }
    // in place on L / R
    void run(float* L, float* R, int n) {
        if (!active()) return;
        for (int i = 0; i < n; ++i) {
            if (gNow != gTarget) { gNow += (gTarget - gNow) * gK; if (std::fabs(gTarget - gNow) < 1e-5f) gNow = gTarget; }
            float mx = slot.mix * gNow;
            float l = L[i], r = R[i], wl = l, wr = r;
            switch (slot.type) {
            case FX_REVERB: reverb(l, r, wl, wr); break;
            case FX_DELAY: delay(l, r, wl, wr); break;
            case FX_FILTER: filter(l, r, wl, wr); break;
            case FX_PHASER: phaser(l, r, wl, wr); break;
            case FX_CHORUS: chorus(l, r, wl, wr); break;
            case FX_COMP: comp(l, r, wl, wr); break;
            default: break;
            }
            // REVERB, DELAY, CHORUS are sends (the dry stays whole, the wet added); the others cross-fade
            bool send = slot.type == FX_REVERB || slot.type == FX_DELAY || slot.type == FX_CHORUS;
            if (send) { L[i] = l + mx * wl; R[i] = r + mx * wr; }
            else { L[i] = l + mx * (wl - l); R[i] = r + mx * (wr - r); }
        }
    }
    float compGainDb() const { return grDb; }   // (the window)

private:
    // an 8-line feedback delay network (a Householder mix), four allpasses diffusing the input, a pre-delay; the lines'
    // gains give SIZE's decay (60 dB), a one-pole in each line the DAMP
    void reverb(float l, float r, float& wl, float& wr) {
        pre.push(0.5f * (l + r));
        float x = pre.at(1.0f + slot.c * 0.1f * fs);
        float dl = x, dr = x;
        for (int i = 0; i < 4; ++i) { dl = allpass(apL[i], dl, 0.6f); dr = allpass(apR[i], dr, 0.6f); }
        float o[8], sum = 0;
        for (int i = 0; i < 8; ++i) {
            float v = rv[i].tap((int)(rv[i].d.size() / 1.6f));
            rvLp[i] += (1.0f - rvDamp) * (v - rvLp[i]);
            o[i] = rvLp[i] * rvG[i];
            sum += o[i];
        }
        float h = sum * 0.25f;   // Householder: o - 2/N sum
        for (int i = 0; i < 8; ++i) rv[i].push(o[i] - h + ((i & 1) ? dr : dl) * 0.35f);
        wl = 0.7f * (o[0] - o[2] + o[4] - o[6]);
        wr = 0.7f * (o[1] - o[3] + o[5] - o[7]);
    }
    static float allpass(Line& a, float x, float g) {
        float d = a.tap((int)a.d.size() - 1);
        float v = x + g * d;
        a.push(v);
        return d - g * v;
    }
    // the delay on the tempo (TIME in 16ths), ping-pong: each echo crosses to the other side, darker each time (TONE)
    void delay(float l, float r, float& wl, float& wr) {
        float dly = std::min((float)dlL.d.size() - 2, delay16(slot.a) * (float)(60.0 / bpmNow / 4.0) * fs);
        float yl = dlL.at(dly), yr = dlR.at(dly);
        float fb = 0.92f * slot.b;
        dlL.push((float)dtL.run(0.5f * (l + r) + fb * yr));
        dlR.push((float)dtR.run(fb * yl));
        wl = yl; wr = yr;
    }
    // a 12 dB lowpass at CUTOFF, its RESO, MOVE a sine over two bars swinging it up to 3 octaves each way
    void filter(float l, float r, float& wl, float& wr) {
        if ((cnt++ & 15) == 0) {
            lfo += 16.0 * bpmNow / 60.0 / 8.0 / fs;
            lfo -= std::floor(lfo);
            float hz = filterHz(slot.a) * std::exp2(3.0f * slot.c * std::sin(6.2831853f * (float)lfo));
            float q = 0.6f + 9.0f * slot.b * slot.b;
            fL.set(fs, hz, q); fR.set(fs, hz, q);
        }
        float lo, bp, hi;
        fL.run(l, lo, bp, hi); wl = lo;
        fR.run(r, lo, bp, hi); wr = lo;
    }
    // six first-order allpasses swept by a sine (RATE), the sides a quarter turn apart; FEEDBACK into the first
    void phaser(float l, float r, float& wl, float& wr) {
        lfo += modHz(slot.a) / fs;
        lfo -= std::floor(lfo);
        float sl = 0.5f + 0.5f * std::sin(6.2831853f * (float)lfo), sr = 0.5f + 0.5f * std::cos(6.2831853f * (float)lfo);
        auto coef = [this](float s) {
            float hz = 200.0f * std::exp2(s * slot.b * 5.0f);
            float t = std::tan(kPi * std::min(hz, fs * 0.45f) / fs);
            return (t - 1) / (t + 1);
        };
        float cl = coef(sl), cr = coef(sr), fb = 0.85f * slot.c;
        float xl = l + fb * fbL, xr = r + fb * fbR;
        for (int i = 0; i < 6; ++i) {
            float yl = cl * xl + phL[i]; phL[i] = xl - cl * yl; xl = yl;
            float yr = cr * xr + phR[i]; phR[i] = xr - cr * yr; xr = yr;
        }
        fbL = xl; fbR = xr;
        wl = 0.5f * (l + xl); wr = 0.5f * (r + xr);
    }
    // two modulated delays round 12 ms, the sides apart by WIDTH
    void chorus(float l, float r, float& wl, float& wr) {
        lfo += modHz(slot.a) / fs;
        lfo -= std::floor(lfo);
        float ph = 6.2831853f * (float)lfo, w = 3.14159265f * slot.c;
        float dep = 0.0002f + 0.006f * slot.b;
        chL.push(l); chR.push(r);
        wl = chL.at((0.012f + dep * std::sin(ph)) * fs);
        wr = chR.at((0.012f + dep * std::sin(ph + w)) * fs);
    }
    // a compressor on both sides at once (their peak), 3 ms attack, RELEASE; the gain it takes made up by half
    void comp(float l, float r, float& wl, float& wr) {
        float pk = std::max(std::fabs(l), std::fabs(r));
        float db = 20.0f * std::log10(pk + 1e-9f);
        float over = db - compThreshDb(slot.a), want = over > 0 ? over * (1.0f - 1.0f / compRatio(slot.b)) : 0.0f;
        float k = want > env ? 1.0f - std::exp(-1.0f / (0.003f * fs)) : 1.0f - std::exp(-1.0f / (compReleaseMs(slot.c) * 0.001f * fs));
        env += (want - env) * k;
        grDb = -env;
        float g = std::pow(10.0f, (-env - 0.5f * compThreshDb(slot.a) * (1.0f - 1.0f / compRatio(slot.b))) / 20.0f);
        wl = l * g; wr = r * g;
    }

    FxSlot slot;
    float fs = 48000;
    double bpmNow = 170, lfo = 0;
    bool on = false;
    int lastType = -1;
    unsigned cnt = 0;
    std::array<Line, 8> rv;
    float rvG[8] = {}, rvLp[8] = {}, rvDamp = 0.5f;
    Line apL[4], apR[4], pre, dlL, dlR, chL, chR;
    BiquadT<double> dtL, dtR;
    Svf fL, fR;
    float phL[6] = {}, phR[6] = {}, fbL = 0, fbR = 0, env = 0, grDb = 0;
    float gNow = 1, gTarget = 1, gK = 0.002f;
};

}  // namespace lbx
