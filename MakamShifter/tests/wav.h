#pragma once
// Lecture / écriture WAV minimales pour le harnais (sans dépendance).
// Lecture : PCM 16/24/32 bits, flottant 32/64 bits, WAVE_FORMAT_EXTENSIBLE ; plusieurs canaux -> moyenne mono.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

namespace wav {

inline bool read (const std::string& path, std::vector<float>& out, int& sampleRate, std::string& err)
{
    FILE* f = std::fopen (path.c_str(), "rb");
    if (! f) { err = "impossible d'ouvrir " + path; return false; }
    std::vector<unsigned char> d;
    unsigned char tmp[65536];
    size_t got;
    while ((got = std::fread (tmp, 1, sizeof tmp, f)) > 0) d.insert (d.end(), tmp, tmp + got);
    std::fclose (f);
    auto u16 = [&] (size_t p) { return (uint32_t) d[p] | ((uint32_t) d[p + 1] << 8); };
    auto u32 = [&] (size_t p) { return u16 (p) | (u16 (p + 2) << 16); };
    if (d.size() < 12 || std::memcmp (d.data(), "RIFF", 4) != 0 || std::memcmp (d.data() + 8, "WAVE", 4) != 0)
    { err = "pas un fichier WAV"; return false; }

    int fmt = 0, ch = 0, bits = 0;
    size_t dataPos = 0, dataLen = 0;
    for (size_t p = 12; p + 8 <= d.size();)
    {
        const uint32_t len = u32 (p + 4);
        if (std::memcmp (d.data() + p, "fmt ", 4) == 0 && p + 8 + 16 <= d.size())
        {
            fmt = (int) u16 (p + 8); ch = (int) u16 (p + 10); sampleRate = (int) u32 (p + 12); bits = (int) u16 (p + 22);
            if (fmt == 0xFFFE && len >= 40) fmt = (int) u16 (p + 8 + 24);   // sous-format de l'extensible
        }
        else if (std::memcmp (d.data() + p, "data", 4) == 0)
        {
            dataPos = p + 8; dataLen = std::min<size_t> (len, d.size() - dataPos);
        }
        p += 8 + len + (len & 1);
    }
    if (dataPos == 0 || ch <= 0) { err = "chunk fmt ou data manquant"; return false; }
    const int bps = bits / 8;
    if (! ((fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && (bits == 32 || bits == 64))))
    { err = "format non géré (" + std::to_string (fmt) + ", " + std::to_string (bits) + " bits)"; return false; }

    const size_t frames = dataLen / (size_t) (bps * ch);
    out.assign (frames, 0.f);
    for (size_t i = 0; i < frames; ++i)
    {
        double s = 0.0;
        for (int c = 0; c < ch; ++c)
        {
            const unsigned char* q = d.data() + dataPos + (i * (size_t) ch + (size_t) c) * (size_t) bps;
            double v = 0.0;
            if (fmt == 1 && bits == 16) v = (int16_t) (q[0] | (q[1] << 8)) / 32768.0;
            else if (fmt == 1 && bits == 24) { int32_t x = q[0] | (q[1] << 8) | (q[2] << 16); if (x & 0x800000) x |= ~0xFFFFFF; v = x / 8388608.0; }
            else if (fmt == 1 && bits == 32) { int32_t x; std::memcpy (&x, q, 4); v = x / 2147483648.0; }
            else if (bits == 32) { float x; std::memcpy (&x, q, 4); v = x; }
            else { double x; std::memcpy (&x, q, 8); v = x; }
            s += v;
        }
        out[i] = (float) (s / ch);
    }
    return true;
}

// float 32 bits (analyse) ou PCM 16 bits (démos)
inline void write (const std::string& path, const std::vector<float>& x, int fs, bool pcm16 = false)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) return;
    const uint16_t fmt = pcm16 ? 1 : 3, ch = 1, bits = pcm16 ? 16 : 32, align = (uint16_t) (bits / 8);
    const uint32_t dataBytes = (uint32_t) x.size() * align, riff = 36 + dataBytes, fmtLen = 16, rate = (uint32_t) fs, br = rate * align;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f);
    std::fwrite (&fmtLen, 4, 1, f); std::fwrite (&fmt, 2, 1, f); std::fwrite (&ch, 2, 1, f);
    std::fwrite (&rate, 4, 1, f); std::fwrite (&br, 4, 1, f); std::fwrite (&align, 2, 1, f); std::fwrite (&bits, 2, 1, f);
    std::fwrite ("data", 1, 4, f); std::fwrite (&dataBytes, 4, 1, f);
    for (float v : x)
    {
        if (pcm16) { const int16_t s = (int16_t) std::lround (std::max (-1.f, std::min (1.f, v)) * 32767.f); std::fwrite (&s, 2, 1, f); }
        else std::fwrite (&v, 4, 1, f);
    }
    std::fclose (f);
}

} // namespace wav
