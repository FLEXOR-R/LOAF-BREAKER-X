// LOAF BREAKER X: reads a WAV (PCM 16 or 24 bit, or 32-bit float; mono or stereo) from memory into a Break. No JUCE:
// the engine's own test reads the same files the plugin carries.
#pragma once
#include "Breaks.h"
#include <cstring>

namespace lbx {

inline bool readWav(const void* data, size_t size, Break& b) {
    const uint8_t* p = (const uint8_t*)data;
    auto u16 = [&](size_t o) { return (uint32_t)p[o] | (uint32_t)p[o + 1] << 8; };
    auto u32 = [&](size_t o) { return u16(o) | u16(o + 2) << 16; };
    if (size < 12 || std::memcmp(p, "RIFF", 4) || std::memcmp(p + 8, "WAVE", 4)) return false;
    int fmt = 0, ch = 0, bits = 0;
    uint32_t rate = 0;
    size_t o = 12;
    while (o + 8 <= size) {
        uint32_t len = u32(o + 4);
        if (!std::memcmp(p + o, "fmt ", 4) && o + 8 + 16 <= size) {
            fmt = (int)u16(o + 8); ch = (int)u16(o + 10); rate = u32(o + 12); bits = (int)u16(o + 22);
            if (fmt == 0xFFFE && len >= 26) fmt = (int)u16(o + 8 + 24);   // WAVE_FORMAT_EXTENSIBLE: the sub-format
        } else if (!std::memcmp(p + o, "data", 4)) {
            if (!ch || !rate || (fmt != 1 && fmt != 3)) return false;
            size_t avail = std::min<size_t>(len, size - o - 8);
            int bps = bits / 8;
            size_t frames = avail / (size_t)(bps * ch);
            const uint8_t* d = p + o + 8;
            b.l.resize(frames); b.r.resize(frames);
            for (size_t i = 0; i < frames; ++i) {
                float s[2] = {0, 0};
                for (int c = 0; c < ch && c < 2; ++c) {
                    const uint8_t* q = d + (i * (size_t)ch + (size_t)c) * (size_t)bps;
                    if (fmt == 3 && bits == 32) { float f; std::memcpy(&f, q, 4); s[c] = f; }
                    else if (bits == 16) s[c] = (float)(int16_t)(q[0] | q[1] << 8) / 32768.0f;
                    else if (bits == 24) s[c] = (float)((int32_t)((uint32_t)q[0] << 8 | (uint32_t)q[1] << 16 | (uint32_t)q[2] << 24) >> 8) / 8388608.0f;
                    else return false;
                }
                b.l[i] = s[0]; b.r[i] = ch > 1 ? s[1] : s[0];
            }
            b.rate = (float)rate;
            return frames > 0;
        }
        o += 8 + len + (len & 1);
    }
    return false;
}

}  // namespace lbx
