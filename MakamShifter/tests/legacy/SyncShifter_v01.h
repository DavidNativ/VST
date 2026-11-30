#pragma once
// Pitch-shifter à deux têtes de lecture (délai variable) synchronisé sur la période.
//
// y(n) = Σ w_i(n) · x(n − d_i(n)),  d_i'(n) = 1 − ratio
// Les deux têtes sont décalées de D/2 = k·T (k périodes entières du signal) :
// pour un signal périodique elles sont donc en phase et le fondu croisé
// entre elles ne crée ni filtrage en peigne ni battement.
// Pour un décalage d'un quart de ton (ratio ≈ 0,971), une tête met ~35 périodes
// à traverser la fenêtre : les fondus sont très lents et inaudibles.
// Latence moyenne ≈ D/2 ≈ une période (12 ms sur le Mi grave, < 3 ms au-dessus du La4).
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace makam_v01 {

class RingBuffer
{
public:
    void allocate (int minSize)
    {
        int n = 1; while (n < minSize) n <<= 1;
        data.assign ((size_t) n, 0.f);
        mask = n - 1;
        w = 0;
    }
    void clear() { std::fill (data.begin(), data.end(), 0.f); w = 0; }
    inline void push (float x) noexcept { data[(size_t) (w & mask)] = x; ++w; }
    inline int64_t writeIndex() const noexcept { return w; }            // index du prochain échantillon
    inline float at (int64_t i) const noexcept { return data[(size_t) (i & mask)]; }

    // Lecture à 'delay' échantillons (fractionnaire) derrière le dernier échantillon écrit.
    // Interpolation de Hermite cubique (il faut delay >= 2).
    inline float readDelayed (double delay) const noexcept
    {
        const double pos = (double) (w - 1) - delay;
        const int64_t i = (int64_t) std::floor (pos);
        const float f = (float) (pos - (double) i);
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    // Copie les n derniers échantillons dans dst (ordre chronologique).
    void copyLatest (float* dst, int n) const noexcept
    {
        const int64_t start = w - n;
        for (int k = 0; k < n; ++k) dst[k] = at (start + k);
    }

    int size() const noexcept { return mask + 1; }

private:
    std::vector<float> data;
    int64_t mask = 0, w = 0;
};

class SyncShifter
{
public:
    // ratio : rapport de fréquence (2^(cents/1200)); periodSamples : période mesurée de la note
    void start (double ratio, double periodSamples, double minHalfWindowSamples)
    {
        r = ratio;
        int k = 1;
        while (k * periodSamples < minHalfWindowSamples) ++k;
        D = 2.0 * k * periodSamples;
        inc = std::abs (1.0 - r) / D;
        phase = 0.0;
    }

    double maxDelay() const noexcept { return dMin + D; }

    inline float process (const RingBuffer& buf) noexcept
    {
        constexpr double pi = 3.14159265358979323846;
        const bool down = r < 1.0;
        const double pA = phase;
        double pB = phase + 0.5; if (pB >= 1.0) pB -= 1.0;

        const double dA = dMin + (down ? pA : 1.0 - pA) * D;
        const double dB = dMin + (down ? pB : 1.0 - pB) * D;
        const double s = std::sin (pi * pA);
        const float wA = (float) (s * s);
        const float wB = 1.f - wA;

        phase += inc; if (phase >= 1.0) phase -= 1.0;
        return wA * buf.readDelayed (dA) + wB * buf.readDelayed (dB);
    }

private:
    double r = 1.0, D = 100.0, inc = 0.0, phase = 0.0;
    static constexpr double dMin = 3.0;
};

} // namespace makam_v01
