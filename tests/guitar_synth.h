// Guitare de synthèse pour les tests : Karplus-Strong à retard fractionnaire, avec la hauteur « vraie »
// connue à chaque échantillon (référence pour mesurer le suivi de hauteur).
#pragma once

#include <cmath>
#include <random>
#include <vector>

namespace gtr
{

struct Truth
{
    int onset;           // échantillon de l'attaque (-1 pour un legato sans attaque)
    int start, end;      // segment où la note sonne
    bool legato = false;
    bool muted = false;  // accord étouffé : aucune note attendue
};

struct Render
{
    std::vector<double> x;       // signal (mono, comme une DI)
    std::vector<double> pitch;   // hauteur vraie (note MIDI), 0 = pas de note
    std::vector<Truth> notes;
};

class String
{
public:
    explicit String (double sr) : sr (sr), hist (8192, 0.0) {}

    // attaque au médiator : bruit filtré (brillance) avec l'effet de position du médiator (peigne) ;
    // le médiator étouffe en partie la vibration précédente
    void pluck (double midi, double amp, std::mt19937& rng, double brightness = 0.6, double decay = 0.996, double damp = 0.05)
    {
        setPitch (midi);
        g = decay;
        for (auto& v : hist) v *= damp;  // le médiator arrête en grande partie la vibration précédente
        std::uniform_real_distribution<double> u (-1.0, 1.0);
        const int L = (int) D;
        exc.assign ((size_t) L, 0.0);
        double lpz = 0;
        std::vector<double> e ((size_t) L);
        for (int i = 0; i < L; ++i) { lpz += brightness * (u (rng) - lpz); e[(size_t) i] = lpz; }
        const int pp = std::max (1, L / 7);
        for (int i = 0; i < L; ++i)
            exc[(size_t) i] = amp * (e[(size_t) i] - (i >= pp ? e[(size_t) (i - pp)] : 0.0));
        epos = 0;
    }

    // hammer-on / pull-off : la hauteur change sans nouvelle attaque
    void hammer (double midi) { setPitch (midi); }

    void setPitch (double midi)
    {
        const double f = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);
        D = sr / f - 0.5;  // le moyenneur de la boucle ajoute 0,5 échantillon
    }

    void mute (double decay) { g = decay; }

    double tick()
    {
        double x = 0.0;
        if (epos < exc.size()) x = exc[epos++];
        // lecture fractionnaire (Lagrange d'ordre 3) de y[n - D] et y[n - D - 1]
        auto rd = [&] (double delay)
        {
            const double rp = (double) n - delay;
            const double fl = std::floor (rp);
            const double t = rp - fl;
            auto at = [&] (double k) { const long m = (long) hist.size(); return hist[(size_t) ((((long) k) % m + m) % m)]; };
            const double ym1 = at (fl - 1), y0 = at (fl), y1 = at (fl + 1), y2 = at (fl + 2);
            return y0 + t * (0.5 * (y1 - ym1) + t * (ym1 - 2.5 * y0 + 2.0 * y1 - 0.5 * y2 + t * (0.5 * (y2 - ym1) + 1.5 * (y0 - y1))));
        };
        const double y = x + g * 0.5 * (rd (D) + rd (D + 1.0));
        hist[(size_t) (n % (long) hist.size())] = y;
        ++n;
        return y;
    }

private:
    double sr, D = 100, g = 0.996;
    std::vector<double> hist, exc;
    size_t epos = 0;
    long n = 0;
};

// Normalise la crête du signal à `peak` (DI typique : crêtes vers -6 dBFS).
inline void normalise (Render& r, double peak)
{
    double m = 0;
    for (double v : r.x) m = std::max (m, std::fabs (v));
    if (m > 0) for (auto& v : r.x) v *= peak / m;
}

} // namespace gtr
