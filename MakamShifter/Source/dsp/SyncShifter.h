#pragma once
// Pitch-shifter à deux têtes de lecture (délai variable) synchronisé sur la période, ratio variable.
//
// y(n) = wA·x(n − dA) + wB·x(n − dB),   dA' = dB' = 1 − ratio (par échantillon)
// Les deux têtes sont séparées de D/2 = k·T (k périodes entières de la note) : pour un signal périodique
// elles sont en phase, le fondu entre elles ne crée ni peigne ni battement.
//
// v0.2 :
//  - les têtes sont repérées par leur délai, pas par une phase : le ratio peut varier à chaque échantillon
//    (glissement), et passer de part et d'autre de 1, sans discontinuité. Les deux têtes avancent à la même
//    vitesse, leur écart reste exactement D/2 = k·T quoi qu'il arrive au ratio.
//  - la fenêtre de délai est centrée sur l'anticipation L : dMin = max(3, L − D/2). Au démarrage, une tête
//    est posée exactement à L (alignée sur le flux sec retardé) et l'autre à L + D/2 (alignée elle aussi,
//    à k périodes près) : passer du sec au décalé ne crée pas de saut de phase.
//  - si D/2 > L − 3 (notes graves : D/2 ≥ 1 période), la fenêtre déborde au-delà de L : le chemin décalé
//    a alors en moyenne plus de latence que L pendant la note (jusqu'à D/2 + 3 échantillons). C'est accepté :
//    la transition se fait sous l'attaque douce, et le son tenu n'en est pas affecté.
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace makam {

constexpr double kPi = 3.14159265358979323846;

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
    // Interpolation de Hermite cubique (il faut delay >= 2 ; un délai entier rend l'échantillon exact).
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
    // Copie n échantillons se terminant à l'index 'end' exclu.
    void copyEndingAt (float* dst, int n, int64_t end) const noexcept
    {
        for (int k = 0; k < n; ++k) dst[k] = at (end - n + k);
    }

    int size() const noexcept { return mask + 1; }

private:
    std::vector<float> data;
    int64_t mask = 0, w = 0;
};

class SyncShifter
{
public:
    // Délai pur L (chemin « sec ») : lecture exacte, sans interpolation.
    void startDry (int latency) noexcept
    {
        dry = true; L = latency; r = 1.0;
    }

    // ratio : 2^(cents/1200) ; periodSamples : période de la note ; latency : L ;
    // minHalf : D/2 minimal en échantillons (3 ms : en dessous, une tête traverse la fenêtre trop vite
    // pour les décalages de ±100 c et le fondu entre têtes devient audible).
    void start (double ratio, double periodSamples, int latency, double minHalf) noexcept
    {
        dry = false;
        L = latency;
        r = ratio;
        T = std::max (8.0, periodSamples);
        const int k = std::max (1, (int) std::ceil (std::max (T, minHalf) / T - 1e-9));
        half = k * T;
        D = 2.0 * half;
        dMin = std::max (3.0, (double) L - half);
        // tête B posée sur L (alignée sur le sec), tête A k périodes plus loin
        dB = std::max (dMin, (double) L);
        dA = dB + half;
        if (dA > dMin + D) dA -= D;
    }

    void setRatio (double ratio) noexcept { r = ratio; }
    double ratio() const noexcept { return r; }
    double period() const noexcept { return T; }
    bool isDry() const noexcept { return dry; }
    // avance de lecture sur le flux sec retardé de L (échantillons) : une tête à délai d < L lit L − d plus tôt
    double readAhead() const noexcept { return dry ? 0.0 : std::max (0.0, (double) L - dMin); }

    // délai maximal lu (pour dimensionner le tampon)
    static double maxDelayFor (double periodSamples, int latency, double minHalf) noexcept
    {
        const double t = std::max (8.0, periodSamples);
        const int k = std::max (1, (int) std::ceil (std::max (t, minHalf) / t - 1e-9));
        return std::max (3.0, (double) latency - k * t) + 2.0 * k * t + 4.0;
    }

    inline float process (const RingBuffer& buf) noexcept
    {
        if (dry) return buf.at (buf.writeIndex() - 1 - L);
        const double s = std::sin (kPi * (dA - dMin) / D);
        const float wA = (float) (s * s);
        const float out = wA * buf.readDelayed (dA) + (1.f - wA) * buf.readDelayed (dB);
        const double v = 1.0 - r;   // descente (r < 1) : le délai grandit ; montée : il diminuit
        dA += v; dB += v;
        const double hi = dMin + D;
        if (dA > hi) dA -= D; else if (dA < dMin) dA += D;
        if (dB > hi) dB -= D; else if (dB < dMin) dB += D;
        return out;
    }

private:
    bool dry = true;
    int L = 0;
    double r = 1.0, T = 100.0, half = 50.0, D = 100.0, dMin = 3.0, dA = 53.0, dB = 3.0;
};

} // namespace makam
