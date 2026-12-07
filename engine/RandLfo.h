// RandLFO : même moteur d'événements, durées en ms, fréquence en Hz ou en cycles, Sync sur le tempo.
// Traduction de rlfo_engine.genexpr / lfo_render() (sans l'Avance, sans les slots de mapping Live).
#pragma once

#include "RandEngine.h"

#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wfloat-equal"
#endif

namespace rnd
{

struct LfoParams
{
    double durlo = 250, durhi = 2000, durdist = 0;
    double sync = 0, grid = 3, tempo = 120;
    double frqmode = 0, frqlo = 0.2, frqhi = 4, cyclo = 0.5, cychi = 2;
    double amplo = 30, amphi = 100;
    double wsin = 100, wtri = 100, wsaw = 100, wramp = 100, wsqr = 0, wsil = 0;
    double startmode = 0, pull = 30, smoo = 20;
    double seed = 1, seedlock = 1;
};

class RandLfo
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; }

    // Remise à zéro de la courbe ; la graine donnée devient l'état du générateur.
    void reset (int64_t seedState) noexcept
    {
        st.clear();
        r = seedState;
    }

    double value() const noexcept { return st.last; }
    int shape() const noexcept { return st.cur.sh; }   // forme de l'événement en cours (affichage)
    int64_t seedState() const noexcept { return r; }

    // Un échantillon de la courbe brute, dans [-1, 1].
    double step (const LfoParams& P) noexcept
    {
        const double SRX = sr;
        auto timing = [&] (int64_t& rr) -> TimingResult
        {
            const double u1 = lcg (rr);
            const double dlo = maxd (1.0, mind (P.durlo, P.durhi));
            const double dhi = maxd (dlo, maxd (P.durlo, P.durhi));
            double dms = dlo * std::pow (dhi / dlo, u1);
            if (P.durdist > 0.5)
            {
                const double dm = std::sqrt (dlo * dhi);
                dms = clampd (-dm * std::log (1.0 - 0.999 * u1), dlo, dhi);
            }
            if (P.sync > 0.5)
            {
                const double gms = std::pow (2.0, P.grid - 3.0) * 60000.0 / maxd (20.0, P.tempo);
                dms = maxd (1.0, std::floor (dms / gms + 0.5)) * gms;
            }
            const double nlen = maxd (1.0, std::floor (dms * 0.001 * SRX));
            const double u3 = lcg (rr);
            double nf;
            if (P.frqmode < 0.5)
            {
                const double flo = maxd (0.001, mind (P.frqlo, P.frqhi));
                const double fhi = maxd (flo, maxd (P.frqlo, P.frqhi));
                nf = flo * std::pow (fhi / flo, u3);
            }
            else
            {
                const double clo = maxd (0.01, mind (P.cyclo, P.cychi));
                const double chi = maxd (clo, maxd (P.cyclo, P.cychi));
                nf = clo * std::pow (chi / clo, u3) / (dms * 0.001);
            }
            return { nlen, mind (0.45, nf / SRX) };
        };
        return engineStep (st, r, P, timing, 1.0, 1.0, SRX);
    }

private:
    VoiceState st;
    int64_t r = 1;
    double sr = 48000.0;
};

} // namespace rnd

#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic pop
#endif
