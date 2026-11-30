// Horloge d'événements de RandGuitar : même hasard que le moteur (Park-Miller, graines), trois déclenchements.
//  - Libre  : durées aléatoires en ms (log-uniforme ou exponentielle bornée, comme RandLFO) ;
//  - Tempo  : jonctions calées sur la grille de l'hôte (position en noires) : la durée tirée est arrondie à un
//             nombre entier de pas de grille, et la jonction tombe exactement sur la grille (pas de dérive) ;
//             transport arrêté : durées arrondies à la grille en ms, comme Sync de RandLFO ;
//  - Attaque : chaque attaque détectée lance un événement.
// À chaque jonction : fondu demi-cosinus de l'ancien vers le nouvel événement sur `Lissage` ms (au moins 2 ms,
// au plus la moitié de l'événement) — jamais de saut instantané.
// Ordre des tirages par événement : durée, puis les tirages du module (via draw()).
#pragma once

#include "RandEngine.h"

namespace rnd
{

struct EventClockParams
{
    int mode = 0;            // 0 Libre, 1 Tempo, 2 Attaque
    double durlo = 100.0, durhi = 800.0;  // ms
    double durdist = 0.0;    // 0 log, 1 expo
    double grid = 2.0;       // index : 0 = 1/32 ... 5 = 1 mesure (comme RandLFO : 2^(grid-3) noires)
    double smoothMs = 10.0;  // Lissage
    double seed = 1.0, seedlock = 1.0;
};

// Contexte de l'échantillon courant (fourni par le plugin)
struct EventContext
{
    bool onset = false;      // attaque détectée à cet échantillon
    bool playing = false;    // transport en lecture
    double ppq = 0.0;        // position en noires (si playing)
    double bpm = 120.0;
};

class EventClock
{
public:
    static constexpr double kMinFadeMs = 2.0;

    void prepare (double sampleRate) noexcept { sr = sampleRate; reset (1); }

    // Remise à zéro : l'événement suivant commence tout de suite.
    void reset (int64_t seedState) noexcept
    {
        r = seedState;
        remain = 0;
        xfLen = 1; xfPos = 1;
        nextBoundary = -1.0;
        count = 0;
        lenSamples = 0;
        first = true;
    }

    void resetFromParams (const EventClockParams& p) noexcept { reset (seedfrom (p.seed)); }
    int64_t seedState() const noexcept { return r; }

    // Avance d'un échantillon ; renvoie true si un nouvel événement commence (le module tire alors ses paramètres
    // avec draw(), dans un ordre fixe).
    bool tick (const EventClockParams& P, const EventContext& c) noexcept
    {
        if (xfPos < xfLen) ++xfPos;
        bool start = false;
        double dms = 0.0;
        if (P.mode == 2)
        {
            start = first || c.onset;
            if (start) dms = drawDuration (P);  // durée indicative (enveloppe des grains), même ordre de tirages
        }
        else if (P.mode == 1 && c.playing)
        {
            const double gb = std::pow (2.0, P.grid - 3.0);  // pas de grille en noires
            if (nextBoundary < 0.0)
                nextBoundary = std::ceil (c.ppq / gb - 1e-9) * gb;  // première jonction sur la grille
            if (c.ppq + 1e-9 >= nextBoundary)
            {
                start = true;
                dms = drawDuration (P);
                const double gms = gb * 60000.0 / maxd (20.0, c.bpm);
                const double k = maxd (1.0, std::floor (dms / gms + 0.5));
                const double here = nextBoundary;
                nextBoundary = here + k * gb;
                dms = k * gms;
            }
        }
        else
        {
            if (P.mode != 1) nextBoundary = -1.0;
            if (--remain <= 0)
            {
                start = true;
                dms = drawDuration (P);
                if (P.mode == 1)
                {
                    const double gms = std::pow (2.0, P.grid - 3.0) * 60000.0 / maxd (20.0, c.bpm);
                    dms = maxd (1.0, std::floor (dms / gms + 0.5)) * gms;
                }
                remain = (int64_t) maxd (1.0, std::floor (dms * 0.001 * sr));
            }
        }
        if (start)
        {
            first = false;
            ++count;
            lenSamples = (int64_t) maxd (1.0, std::floor (dms * 0.001 * sr));
            const double minFade = kMinFadeMs * 0.001 * sr;
            double xf = maxd (minFade, P.smoothMs * 0.001 * sr);
            if (P.mode != 2) xf = mind (xf, maxd (minFade, 0.5 * (double) lenSamples));
            xfLen = (int) maxd (1.0, std::floor (xf));
            xfPos = 0;
        }
        return start;
    }

    double draw() noexcept { return lcg (r); }

    // Gain du nouvel événement pendant le fondu (0 -> 1, demi-cosinus) ; l'ancien reçoit 1 - gain.
    double fadeIn() const noexcept { return xfPos >= xfLen ? 1.0 : 0.5 - 0.5 * std::cos (kPi * xfPos / xfLen); }
    bool fading() const noexcept { return xfPos < xfLen; }
    int64_t eventCount() const noexcept { return count; }
    int64_t eventLength() const noexcept { return lenSamples; }  // en échantillons (indicatif en mode Attaque)

private:
    double drawDuration (const EventClockParams& P) noexcept
    {
        const double u1 = lcg (r);
        const double dlo = maxd (1.0, mind (P.durlo, P.durhi));
        const double dhi = maxd (dlo, maxd (P.durlo, P.durhi));
        double dms = dlo * std::pow (dhi / dlo, u1);
        if (P.durdist > 0.5)
        {
            const double dm = std::sqrt (dlo * dhi);
            dms = clampd (-dm * std::log (1.0 - 0.999 * u1), dlo, dhi);
        }
        return dms;
    }

    double sr = 48000.0;
    int64_t r = 1, remain = 0, count = 0, lenSamples = 0;
    int xfLen = 1, xfPos = 1;
    double nextBoundary = -1.0;
    bool first = true;
};

} // namespace rnd
