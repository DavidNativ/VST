// Suréchantillonnage x1 / x2 / x4 pour la distorsion, à latence constante (28 échantillons dans les trois modes).
// Filtres FIR à fenêtre de Kaiser (β 7,86, ~80 dB), coupure à la moitié de la fréquence d'origine :
//   x4 : 113 coefficients à 4·fs (retard 56 = 14 échantillons à fs), interpolation polyphase + décimation ;
//   x2 :  57 coefficients à 2·fs (retard 28 = 14 à fs) ;
//   x1 : retard pur de 28 échantillons (même latence : la changer imposerait un recalcul à l'hôte).
// Montée + descente = 28 échantillons exacts à fs : le signal sec peut être aligné par un simple retard entier.
#pragma once

#include <cmath>
#include <vector>

namespace rnd
{

class Oversampler
{
public:
    static constexpr int kLatency = 28;

    void prepare (int factor)
    {
        F = factor == 4 ? 4 : factor == 2 ? 2 : 1;
        N = F == 4 ? 113 : F == 2 ? 57 : 1;
        h.assign ((size_t) N, 0.0);
        if (F > 1)
        {
            const double fc = 0.5 / F;  // cycles par échantillon suréchantillonné
            const double M = (N - 1) * 0.5, beta = 7.86;
            for (int m = 0; m < N; ++m)
            {
                const double t = m - M;
                const double sinc = 2 * m == N - 1 ? 2.0 * fc : std::sin (2.0 * 3.141592653589793 * fc * t) / (3.141592653589793 * t);
                const double r = (m - M) / M;
                h[(size_t) m] = sinc * besselI0 (beta * std::sqrt (std::fmax (0.0, 1.0 - r * r))) / besselI0 (beta);
            }
            double sum = 0.0;
            for (double v : h) sum += v;
            for (auto& v : h) v /= sum;  // gain continu exact
        }
        histIn.assign ((size_t) (N / F + 2), 0.0);
        histOs.assign ((size_t) (N + F), 0.0);
        delay.assign ((size_t) kLatency + 1, 0.0);
        reset();
    }

    void reset()
    {
        std::fill (histIn.begin(), histIn.end(), 0.0);
        std::fill (histOs.begin(), histOs.end(), 0.0);
        std::fill (delay.begin(), delay.end(), 0.0);
        pIn = pOs = pDel = 0;
    }

    int factor() const noexcept { return F; }

    // Un échantillon à fs -> F échantillons à F·fs dans out[0..F-1]
    void up (double x, double* out) noexcept
    {
        if (F == 1) { out[0] = x; return; }
        const int L = (int) histIn.size();
        pIn = (pIn + 1) % L;
        histIn[(size_t) pIn] = x;
        for (int p = 0; p < F; ++p)
        {
            double y = 0.0;
            for (int j = 0, m = p; m < N; ++j, m += F)
                y += h[(size_t) m] * histIn[(size_t) ((pIn - j + L) % L)];
            out[p] = F * y;
        }
    }

    // F échantillons à F·fs -> un échantillon à fs
    double down (const double* in) noexcept
    {
        if (F == 1)
        {
            // x1 : retard pur pour garder la latence constante
            delay[(size_t) pDel] = in[0];
            pDel = (pDel + 1) % (int) delay.size();
            return delay[(size_t) pDel];
        }
        for (int p = 0; p < F; ++p)
        {
            pOs = (pOs + 1) % (int) histOs.size();
            histOs[(size_t) pOs] = in[p];
        }
        // sortie prise à la phase 0 du groupe (le plus ancien des F échantillons) : retard total exactement
        // (N - 1) échantillons suréchantillonnés = 28 à fs
        const int L = (int) histOs.size();
        const int base = pOs - (F - 1);
        double y = 0.0;
        for (int m = 0; m < N; ++m)
            y += h[(size_t) m] * histOs[(size_t) (((base - m) % L + L) % L)];
        return y;
    }

private:
    static double besselI0 (double x)
    {
        double s = 1.0, t = 1.0;
        for (int k = 1; k < 40; ++k)
        {
            t *= (x / (2.0 * k)) * (x / (2.0 * k));
            s += t;
        }
        return s;
    }

    int F = 1, N = 1;
    std::vector<double> h, histIn, histOs, delay;
    int pIn = 0, pOs = 0, pDel = 0;
};

} // namespace rnd
