// Tests du moteur RandTaraf : accordage, sélectivité des cordes sympathiques, durée de résonance, pluie,
// déterminisme, bornes, coût de calcul.
#include "../engine/RandTaraf.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace rnd;

static int failures = 0;
static void check (bool ok, const char* what, double v = 0)
{
    std::printf ("%-62s %s  (%g)\n", what, ok ? "OK" : "ECHEC", v);
    if (! ok) ++failures;
}

// joue une sinusoïde (fréquence f, amplitude a) pendant `on` s, puis du silence ; renvoie la partie résonance
static std::vector<double> run (RandTaraf& e, double sr, double f, double a, double on, double total)
{
    std::vector<double> wet;
    for (long n = 0; n < (long) (total * sr); ++n)
    {
        const double t = (double) n / sr;
        const double x = t < on ? a * std::sin (6.283185307 * f * t) : 0.0;
        double l, r;
        e.process (x, x, l, r);
        wet.push_back (e.wetSum());
    }
    return wet;
}
static double rms (const std::vector<double>& v, double sr, double t0, double t1)
{
    double s = 0;
    long n = 0;
    for (long k = (long) (t0 * sr); k < (long) (t1 * sr) && k < (long) v.size(); ++k, ++n) s += v[(size_t) k] * v[(size_t) k];
    return std::sqrt (s / std::max (1L, n));
}

int main()
{
    const double sr = 48000.0;
    TarafParams p;
    p.rain = 0; p.drift = 0; p.chorus = 0; p.jawari = 0;
    // 1. accordage : mi andalou, registre medio
    {
        RandTaraf e; e.prepare (sr); e.setParams (p);
        const double expect[] = { 52, 53, 56, 57, 59, 60, 62, 64, 65, 68, 69, 71 };
        bool ok = e.numStrings() == 12;
        for (int k = 0; k < 12 && ok; ++k) ok = std::fabs (e.stringMidi (k) - expect[k]) < 1e-9;
        check (ok, "accordage : mi fa sol# la si do ré (andalou), 12 cordes", e.stringMidi (2));
    }
    // 2. sélectivité : mi3 (une corde) réveille bien plus qu'un ré#3+40 c (entre deux cordes)
    {
        RandTaraf a; a.prepare (sr); a.setParams (p);
        RandTaraf b; b.prepare (sr); b.setParams (p);
        const auto wa = run (a, sr, 164.81, 0.2, 1.0, 2.0);
        const auto wb = run (b, sr, 159.3, 0.2, 1.0, 2.0);
        const double ra = rms (wa, sr, 1.2, 1.8), rb = rms (wb, sr, 1.2, 1.8);
        const double dB = 20 * std::log10 (ra / std::max (rb, 1e-12));
        check (dB > 10.0, "sympathie : corde accordée >= 10 dB au-dessus d'une note entre deux cordes", dB);
    }
    // 3. durée : T60 réglé à 3 s → décroissance mesurée entre 2 et 4,5 s
    {
        TarafParams q = p; q.sustain = 3.0;
        RandTaraf e; e.prepare (sr); e.setParams (q);
        const auto w = run (e, sr, 164.81, 0.2, 0.5, 4.0);
        const double r1 = rms (w, sr, 0.8, 1.0), r2 = rms (w, sr, 2.3, 2.5);
        const double decayDbPerS = 20 * std::log10 (r1 / r2) / 1.5;
        const double t60 = 60.0 / decayDbPerS;
        check (t60 > 2.0 && t60 < 4.5, "sustain 3 s : T60 mesuré", t60);
    }
    // 4. pluie : sans entrée, des cordes effleurées
    {
        TarafParams q = p; q.rain = 3.0;
        RandTaraf e; e.prepare (sr); e.setParams (q);
        const auto w = run (e, sr, 0, 0, 0, 4.0);
        const double r = rms (w, sr, 0.5, 4.0);
        check (r > 1e-3, "pluie : halo audible sans jouer", 20 * std::log10 (r + 1e-12));
    }
    // 5. déterminisme, bornes (jawari, chœur, dérive, entrée forte)
    {
        TarafParams q = p; q.jawari = 100; q.chorus = 20; q.drift = 100; q.rain = 5; q.sympathy = 100; q.mix = 100; q.strings = 16;
        RandTaraf a, b; a.prepare (sr); b.prepare (sr); a.setParams (q); b.setParams (q);
        double d = 0, pk = 0;
        bool fin = true;
        for (long n = 0; n < (long) (6 * sr); ++n)
        {
            const double x = 0.9 * std::sin (6.283185307 * 82.4 * n / sr) * (std::fmod (n / sr, 0.5) < 0.2 ? 1 : 0);
            double l1, r1, l2, r2;
            a.process (x, x, l1, r1);
            b.process (x, x, l2, r2);
            d = std::max (d, std::fabs (l1 - l2));
            pk = std::max (pk, std::max (std::fabs (l1), std::fabs (r1)));
            fin = fin && std::isfinite (l1) && std::isfinite (r1);
        }
        check (d == 0.0, "même graine : sortie identique au bit près", d);
        check (fin && pk <= 1.0, "réglages extrêmes, entrée forte : finie, crête <= 0 dBFS", pk);
    }
    // 6. coût : 16 cordes doublées
    {
        TarafParams q = p; q.strings = 16; q.chorus = 8; q.jawari = 30; q.drift = 40; q.rain = 1;
        RandTaraf e; e.prepare (sr); e.setParams (q);
        const auto t0 = std::chrono::steady_clock::now();
        run (e, sr, 220, 0.2, 10.0, 20.0);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        check (s < 20.0 * 0.15, "CPU (16 cordes doublées, jawari) < 15 % d'un cœur", 100.0 * s / 20.0);
    }
    std::printf (failures == 0 ? "TOUT OK\n" : "%d ECHEC(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
