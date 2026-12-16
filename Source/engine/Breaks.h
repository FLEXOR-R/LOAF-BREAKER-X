// LOAF BREAKER X: the break player. A break is a stereo loop with its tempo, cut on an even grid into 16th slices (up
// to 8 bars, 128). Each slice has its roles, K S H (the Slice Map: worked out at load, changed by hand), so a step can
// ask for "a snare of the break" rather than a number. A slice starts from its beginning at the tempo's speed (the
// break stays on the beat whatever the tempo), forwards or reversed, pitched, its speed ramped (TAPE, RISE, DIVE) or
// gated (CUT). The voice playing fades out over 3 ms at every new slice while the new one fades in over 1, so a cut
// never clicks; a start never takes a voice still sounding (several starts within 3 ms: MIDI ONLY's notes together, a
// key right after a step, an x8 ratchet in DOUBLE past 312 BPM), and a fade begins from the level the voice has. Read through a windowed sinc whose
// cutoff follows the speed (Resample.h): sped up or pitched up, nothing folds back. KEEP PITCH: the slices at their own
// speed whatever the tempo (each still starts on its step), so a break plays at 230 BPM without going up.
#pragma once
#include "Resample.h"
#include <array>
#include <string>
#include <vector>

namespace lbx {

constexpr uint8_t R_K = 1, R_S = 2, R_H = 4;   // a slice's roles

struct Break {
    std::string name;
    float bpm = 170;
    int bars = 2;
    float rate = 44100;   // the file's
    bool user = false;    // imported (kept inside the project)
    std::vector<float> l, r;
    std::array<uint8_t, 128> roles{};   // (fixed: a role changed by hand is a byte written, never a reallocation)
    int slices() const { return std::min(128, bars * 16); }
    int len() const { return (int)l.size(); }
    float sliceStart(int s) const { return (float)len() * (float)s / (float)slices(); }
    // the level brought to about -14 dB RMS, so every break sits alike
    void normalize() {
        double e = 0;
        for (size_t i = 0; i < l.size(); ++i) e += 0.5 * ((double)l[i] * l[i] + (double)r[i] * r[i]);
        float rms = (float)std::sqrt(e / (double)std::max<size_t>(1, l.size()));
        if (rms < 1e-6f) return;
        float g = 0.2f / rms;
        for (size_t i = 0; i < l.size(); ++i) { l[i] *= g; r[i] *= g; }
    }
    // the bars and tempo of a loop of n samples: the number of bars (1 2 4 8) whose tempo lands nearest the hint (a
    // number in the file's name), else nearest 165 BPM
    static void guess(int n, float rate, float hintBpm, int& barsOut, float& bpmOut) {
        float secs = (float)n / rate, best = 1e9f;
        barsOut = 2; bpmOut = 480.0f / std::max(secs, 0.1f);
        for (int b : {1, 2, 4, 8}) {
            float bpm = 240.0f * (float)b / secs;
            float d = hintBpm > 0 ? std::fabs(bpm - hintBpm) : std::fabs(std::log2(bpm / 165.0f));
            if (bpm >= 60 && bpm <= 300 && d < best) { best = d; barsOut = b; bpmOut = bpm; }
        }
    }
    // the Slice Map: each slice's attack (its first 40 ms) by band, against the rest of the break. A kick is a hit
    // heavy in the lows, a snare a loud hit in the mids and noise, a hat a quieter one bright on top.
    void analyse() {
        int n = slices();
        roles.fill(0);
        if (!len()) return;
        std::vector<float> lo((size_t)n), mid((size_t)n), hi((size_t)n), tot((size_t)n), hit((size_t)n);
        int w = std::max(64, (int)(0.04f * rate));
        for (int s = 0; s < n; ++s) {
            Biquad a, b, c;
            a.lowpass(rate, 130.0f, 0.707f); b.bandpass(rate, 700.0f, 0.5f); c.highpass(rate, 6500.0f, 0.707f);
            int st = (int)sliceStart(s);
            double el = 0, em = 0, eh = 0, et = 0, pre = 0;
            for (int i = -w / 2; i < w; ++i) {   // a little before, to settle the filters
                int k = st + i;
                float x = k >= 0 && k < len() ? 0.5f * (l[(size_t)k] + r[(size_t)k]) : 0.0f;
                float yl = a.run(x), ym = b.run(x), yh = c.run(x);
                if (i < 0) { if (i >= -w / 4) pre += (double)x * x; continue; }
                el += (double)yl * yl; em += (double)ym * ym; eh += (double)yh * yh; et += (double)x * x;
            }
            lo[(size_t)s] = (float)el; mid[(size_t)s] = (float)em; hi[(size_t)s] = (float)eh; tot[(size_t)s] = (float)et;
            hit[(size_t)s] = (float)((et / (double)w) / (pre / (double)(w / 4) + 1e-9));
        }
        auto rank = [&](const std::vector<float>& v, float q) {   // the value at quantile q
            std::vector<float> c = v;
            std::sort(c.begin(), c.end());
            return c[(size_t)std::clamp((int)(q * (float)(n - 1)), 0, n - 1)];
        };
        float totMed = rank(tot, 0.5f);
        std::vector<float> ls((size_t)n), ms((size_t)n), hs((size_t)n);
        for (int s = 0; s < n; ++s) {
            float t = tot[(size_t)s] + 1e-12f;
            ls[(size_t)s] = lo[(size_t)s] / t; ms[(size_t)s] = mid[(size_t)s] / t; hs[(size_t)s] = hi[(size_t)s] / t;
        }
        float lq = rank(ls, 0.7f), mq = rank(ms, 0.6f), hq = rank(hs, 0.6f);
        for (int s = 0; s < n; ++s) {
            bool attack = hit[(size_t)s] > 1.6f || s == 0, loud = tot[(size_t)s] >= totMed;
            uint8_t rl = 0;
            if (attack && loud && ls[(size_t)s] >= lq) rl |= R_K;
            if (attack && loud && ms[(size_t)s] >= mq && ls[(size_t)s] < lq * 1.2f) rl |= R_S;
            if (!(rl & (R_K | R_S)) && hs[(size_t)s] >= hq) rl |= R_H;
            roles[(size_t)s] = rl;
        }
        // at least one of each: the best candidate
        auto ensure = [&](uint8_t bit, const std::vector<float>& score) {
            for (int s = 0; s < n; ++s) if (roles[(size_t)s] & bit) return;
            int b = 0;
            for (int s = 1; s < n; ++s) if (score[(size_t)s] * tot[(size_t)s] > score[(size_t)b] * tot[(size_t)b]) b = s;
            roles[(size_t)b] |= bit;
        };
        ensure(R_K, ls); ensure(R_S, ms); ensure(R_H, hs);
    }
};

// how a slice is started
enum BreakFx : uint8_t { BFX_NONE, BFX_REV, BFX_TAPE, BFX_OCTUP, BFX_OCTDN, BFX_CUT, BFX_RISE, BFX_DIVE, BFX_N };
inline const char* bfxName(int i) {
    static const char* N[BFX_N] = {"-", "REV", "TAPE", "OCT+", "OCT-", "CUT", "RISE", "DIVE"};
    return N[i < 0 || i >= BFX_N ? 0 : i];
}

struct PlayOpt {
    float pitch = 0;        // semitones
    bool rev = false;
    float gain = 1;
    uint8_t mixRoles = R_K | R_S | R_H;   // BREAK MIX: the roles whose level this slice takes (ON KICK, ON 5+13 narrow it)
    int fx = BFX_NONE;
    float stepLen = 0;      // samples a 16th (what TAPE, RISE, DIVE, CUT last)
};

class BreakPlayer {
public:
    void prepare(float sampleRate) { fs = sampleRate; for (Voice& x : v) x.on = false; }
    // another break: what sounds fades out over 3 ms reading its own (each voice keeps the break it began on)
    void setBreak(const Break* b) { if (b != br) { br = b; stop(); } }
    const Break* get() const { return br; }
    // where in the break the voice playing is, 0..1 (the screen's playhead), or -1
    float position() const { const Voice& c = v[cur]; return br && c.on && br->len() ? (float)(c.pos / br->len()) : -1.0f; }
    uint8_t rolesSounding() const { return v[cur].on && !v[cur].fading ? v[cur].roles : 0; }   // (R_*)
    int sliceSounding() const { return v[cur].on && !v[cur].fading ? v[cur].slice : -1; }
    // the BREAK MIX level the slice sounding takes: 1 kick, 2 snare, 3 hat, 0 none (the DUCK's SPARE RAISED)
    int roleSounding() const { return v[cur].on && !v[cur].fading ? v[cur].role : 0; }
    // the speed: the tempo over the break's (KEEP PITCH: none of it), times the file's rate over ours, times the pitch
    void setSpeed(float tempo, float pitchSemis, bool keepPitch = false) {
        spTempo = tempo; spKeep = keepPitch; spPitch = std::exp2(pitchSemis / 12.0);
        if (br) speed = speedOf(br);
    }
    double speedOf(const Break* b) const { return (spKeep ? 1.0 : (double)spTempo / b->bpm) * b->rate / fs * spPitch; }
    // starts slice s from frac of its length (0 its start)
    void play(int s, float frac = 0.0f, const PlayOpt& o = PlayOpt()) {
        if (!br || br->len() == 0) return;
        int ns = br->slices();
        s = ((s % ns) + ns) % ns;
        Voice& old = v[cur];
        fadeOut(old);
        cur = freeVoice();
        Voice& n = v[cur];
        float st = br->sliceStart(s), w = br->sliceStart(s + 1) - st;
        n = Voice();
        n.on = true; n.slice = s; n.gain = o.gain; n.b = br;
        {   // BREAK MIX: the slice's role, a snare's first, then a kick's, then a hat's
            uint8_t r = br->roles[(size_t)s & 127];
            n.roles = r;
            n.role = (r & R_S) ? 2 : (r & R_K) ? 1 : (r & R_H) ? 3 : 0;
            if (n.role && !(o.mixRoles & (n.role == 1 ? R_K : n.role == 2 ? R_S : R_H))) n.role = 0;
        }
        n.dir = o.rev ? -1.0f : 1.0f;
        n.pos = o.rev ? (double)st + w * (1.0f - frac) - 1.0 : (double)st + frac * w;
        n.rate = semis(o.pitch);
        applyFx(n, o.fx, o.stepLen);
    }
    // from a place in the break (in samples), not a slice's start (FREEZE)
    void playAt(double pos, const PlayOpt& o = PlayOpt()) {
        if (!br || br->len() == 0) return;
        double bl = (double)br->len();
        pos = std::fmod(std::fmod(pos, bl) + bl, bl);
        play((int)(pos / bl * br->slices()), 0.0f, o);
        v[cur].pos = pos;
    }
    // where the voice playing is, in samples (-1 none)
    double voicePos() const { return v[cur].on && !v[cur].fading ? v[cur].pos : -1.0; }
    // every voice's speed times m, reached over `samples` (HALF SPEED, VINYL)
    void rampSpeed(float m, float samples) { mulT = m; mulStep = (m - mul) / std::max(1.0f, samples); }
    float speedMul() const { return mul; }
    // an effect on what already sounds (a step that starts nothing)
    void fxNow(int fx, float stepLen) { if (v[cur].on && !v[cur].fading) applyFx(v[cur], fx, stepLen); }
    void stop() { for (Voice& x : v) fadeOut(x); }
    // BREAK MIX's levels (kick, snare, hat slices), reached over ~80 ms
    void setRoleGains(float k, float sn, float h) { roleT[0] = k; roleT[1] = sn; roleT[2] = h; }
    float roleGain(int r) const { return roleG[r]; }
    // adds into l, r
    void render(float* l, float* r, int n, float gain) {
        const SincBank& sb = SincBank::get();
        double vsp[kVoices];
        for (int vi = 0; vi < kVoices; ++vi) vsp[vi] = v[vi].on ? speedOf(v[vi].b) : 0.0;
        const float rk = 1.0f - std::exp(-1.0f / (0.025f * fs));
        for (int i = 0; i < n; ++i) {
            for (int r = 0; r < 3; ++r) roleG[r] += (roleT[r] - roleG[r]) * rk;
            if (std::fabs(mul - mulT) > 1e-7f) { mul += mulStep; if ((mulStep > 0 && mul > mulT) || (mulStep < 0 && mul < mulT)) mul = mulT; }
            float a = 0, b = 0;
            for (int vi = 0; vi < kVoices; ++vi) {
                Voice& x = v[vi];
                if (!x.on) continue;
                const Break* xb = x.b;
                int len = xb->len();
                double bl = (double)len;
                float g = x.gain;
                if (x.role) g *= roleG[x.role - 1];
                if (x.fading) {
                    x.fade -= 1.0f / (0.003f * fs);
                    if (x.fade <= 0) { x.on = false; continue; }
                    g *= x.fade;
                } else if (x.in < 1.0f) {
                    x.in = std::min(1.0f, x.in + 1.0f / (0.001f * fs));
                    g *= x.in;
                }
                if (x.gate > 0 && --x.gate == 0) fadeOut(x);
                double step = vsp[vi] * x.rate * mul;
                int ti = sb.pick(step);
                a += sb.read(xb->l.data(), len, x.pos, ti) * g;
                b += sb.read(xb->r.data(), len, x.pos, ti) * g;
                x.pos += step * x.dir;
                x.rate = std::max(0.0f, x.rate + x.rateD) * x.rateM;
                if (x.rampLeft > 0 && --x.rampLeft == 0) {
                    x.rateD = 0; x.rateM = 1;
                    if (x.rate <= 0.0005f) fadeOut(x);
                }
                if (x.pos >= bl) x.pos -= bl;   // runs on round the loop until the next step, either way
                else if (x.pos < 0) x.pos += bl;
            }
            l[i] += a * gain; r[i] += b * gain;
        }
    }

private:
    struct Voice {
        bool on = false, fading = false;
        double pos = 0;
        float fade = 0, in = 0, gain = 1, dir = 1, rate = 1, rateD = 0, rateM = 1;
        int slice = 0, gate = 0, rampLeft = 0;
        uint8_t role = 0;   // 1 kick, 2 snare, 3 hat: the BREAK MIX level it takes; 0 none
        uint8_t roles = 0;  // the slice's own (R_*: the DUCK's SPARE)
        const Break* b = nullptr;   // the break it reads (another may come in while it fades)
    };
    // a voice's fade out begins from where its level is (its fade in may not be done); one already fading goes on
    static void fadeOut(Voice& x) { if (x.on && !x.fading) { x.fade = x.in; x.fading = true; } }
    // the voice a new slice takes: the one after the voice playing when it is free (two voices taking turns, as
    // always), else any free one, else the quietest of those fading
    int freeVoice() const {
        int n = cur ^ 1;
        if (!v[n].on) return n;
        for (int i = 0; i < kVoices; ++i) if (i != cur && !v[i].on) return i;
        int q = n;
        for (int i = 0; i < kVoices; ++i) if (i != cur && v[i].fade < v[q].fade) q = i;
        return q;
    }
    static void applyFx(Voice& x, int fx, float stepLen) {
        float L = std::max(stepLen, 64.0f);
        switch (fx) {
        case BFX_REV: x.dir = -x.dir; break;
        case BFX_TAPE: x.rateD = -x.rate / L; x.rateM = 1; x.rampLeft = (int)L; break;            // down to a stop
        case BFX_OCTUP: x.rate *= 2.0f; break;
        case BFX_OCTDN: x.rate *= 0.5f; break;
        case BFX_CUT: x.gate = std::max(1, (int)(0.25f * L)); break;
        case BFX_RISE: x.rateM = std::exp2(1.0f / L); x.rateD = 0; x.rampLeft = (int)L; break;   // up an octave
        case BFX_DIVE: x.rateM = std::exp2(-1.0f / L); x.rateD = 0; x.rampLeft = (int)L; break;  // down an octave
        default: break;
        }
    }
    const Break* br = nullptr;
    float fs = 44100, roleT[3] = {1, 1, 1}, roleG[3] = {1, 1, 1}, mul = 1, mulT = 1, mulStep = 0;
    double speed = 1, spPitch = 1;
    float spTempo = 170;
    bool spKeep = false;
    static constexpr int kVoices = 6;   // the voice playing and up to five still fading out
    Voice v[kVoices];
    int cur = 0;
};

}  // namespace lbx
