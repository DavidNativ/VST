// Tests du découpeur granulaire (RandGuitar 2b).
#include "../engine/RandGranular.h"

#include <chrono>
#include <complex>
#include <cstdio>
#include <random>
#include <string>

static int failures = 0;
static void check (bool ok, const std::string& what, double v)
{
    std::printf ("%-70s %s  (%.4g)\n", what.c_str(), ok ? "OK  " : "ECHEC", v);
    if (! ok) ++failures;
}

static const double sr = 48000.0;
static const rnd::EventContext idle;

// fréquence par comptage des passages par zéro montants (interpolés) sur [a, b)
static double freqOf (const std::vector<double>& y, size_t a, size_t b)
{
    double first = -1, last = -1;
    int n = 0;
    for (size_t i = a + 1; i < b; ++i)
        if (y[i - 1] < 0 && y[i] >= 0)
        {
            const double t = (double) (i - 1) + y[i - 1] / (y[i - 1] - y[i]);
            if (first < 0) first = t;
            last = t;
            ++n;
        }
    return n > 1 ? (n - 1) * sr / (last - first) : 0.0;
}

static rnd::GranularParams fixedGrains (double st, double lenMs, bool reverse = false)
{
    rnd::GranularParams p;
    p.clock.durlo = p.clock.durhi = lenMs;
    p.speedLo = p.speedHi = st;
    p.harmonic = false;
    p.reverseProb = reverse ? 100 : 0;
    p.envelope = rnd::EnvFlat;
    p.gainLo = p.gainHi = 0;
    p.backLo = p.backHi = 1.0;
    return p;
}

int main()
{
    // 1) justesse des vitesses : sinus 440 Hz, grains longs à vitesse fixe
    for (double st : { 12.0, -7.0, 0.0 })
    {
        rnd::RandGranular g;
        g.setParams (fixedGrains (st, 1500));
        g.prepare (sr);
        std::vector<double> y;
        for (int i = 0; i < (int) sr * 6; ++i)
        {
            double l = 0.3 * std::sin (2 * rnd::kPi * 440 * i / sr), r = l;
            g.process (l, r, idle);
            y.push_back (l);
        }
        // mesure au milieu d'un grain (loin des jonctions) : grains de 1,5 s à partir de t = 0
        const double f = freqOf (y, (size_t) (3.2 * sr), (size_t) (4.2 * sr));
        const double want = 440.0 * std::pow (2.0, st / 12.0);
        char w[96];
        std::snprintf (w, sizeof w, "vitesse %+.0f demi-tons : %.2f Hz mesuré pour %.2f Hz", st, f, want);
        check (std::fabs (f / want - 1.0) < 0.001, w, 1200 * std::log2 (f / want));
    }

    // 2) qualité de l'interpolation (Hermite) : sinus 1 kHz relu à -6 demi-tons, résidu après sinus ajusté
    {
        rnd::RandGranular g;
        g.setParams (fixedGrains (-6.0, 3000));
        g.prepare (sr);
        std::vector<double> y;
        for (int i = 0; i < (int) sr * 5; ++i)
        {
            double l = 0.3 * std::sin (2 * rnd::kPi * 1000 * i / sr), r = l;
            g.process (l, r, idle);
            y.push_back (l);
        }
        const size_t a = (size_t) (3.5 * sr), b = (size_t) (4.5 * sr);
        const double f = 1000.0 * std::pow (2.0, -6.0 / 12.0);
        // projection sur sin/cos à f : énergie du résidu = distorsion + bruit d'interpolation
        double sc = 0, ss = 0, e = 0;
        for (size_t i = a; i < b; ++i) { sc += y[i] * std::cos (2 * rnd::kPi * f * i / sr); ss += y[i] * std::sin (2 * rnd::kPi * f * i / sr); }
        sc *= 2.0 / (b - a); ss *= 2.0 / (b - a);
        double res = 0;
        for (size_t i = a; i < b; ++i)
        {
            const double fit = sc * std::cos (2 * rnd::kPi * f * i / sr) + ss * std::sin (2 * rnd::kPi * f * i / sr);
            res += (y[i] - fit) * (y[i] - fit);
            e += fit * fit;
        }
        const double db = 10 * std::log10 (res / e);
        check (db < -60.0, "interpolation d'Hermite : résidu à -6 demi-tons (1 kHz) < -60 dB", db);
    }

    // 3) lecture à l'envers : entrée = rampe montante ; dans un grain inversé, la sortie descend
    {
        rnd::RandGranular g;
        g.setParams (fixedGrains (0.0, 800, true));
        g.prepare (sr);
        std::vector<double> y;
        for (int i = 0; i < (int) sr * 3; ++i)
        {
            double l = 1e-5 * i, r = l;
            g.process (l, r, idle);
            y.push_back (l);
        }
        const size_t a = (size_t) (1.7 * sr), b = (size_t) (2.2 * sr);  // dans un grain (grains de 0,8 s)
        const double slope = (y[b] - y[a]) / (double) (b - a);
        check (slope < -0.9e-5 && slope > -1.1e-5, "lecture à l'envers : pente de la rampe inversée (-1e-5 attendu)", slope);
    }

    // 4) gel : 2 s de 440 Hz, gel, puis l'entrée passe à 660 Hz : la sortie reste à 440 Hz
    {
        auto p = fixedGrains (0.0, 300);
        p.backLo = 0.2; p.backHi = 1.5;
        rnd::RandGranular g;
        g.setParams (p);
        g.prepare (sr);
        std::vector<double> y;
        for (int i = 0; i < (int) sr * 6; ++i)
        {
            if (i == (int) (2 * sr)) { p.freeze = true; g.setParams (p); }
            const double f = i < 2 * sr ? 440.0 : 660.0;
            double l = 0.3 * std::sin (2 * rnd::kPi * f * i / sr), r = l;
            g.process (l, r, idle);
            y.push_back (l);
        }
        // fréquence sur des fenêtres de 50 ms au milieu des grains : toujours 440
        double worst = 0;
        for (double t = 3.0; t < 5.8; t += 0.3)
        {
            const double f = freqOf (y, (size_t) ((t + 0.1) * sr), (size_t) ((t + 0.15) * sr));
            worst = std::max (worst, std::fabs (f - 440.0));
        }
        check (worst < 2.0, "gel : après le gel, les grains rejouent le passé figé (440 Hz, pas 660)", worst);
    }

    // 5) la lecture ne rattrape jamais l'écriture : vitesse x4, grains de 400 ms, recul tiré minuscule
    {
        auto p = fixedGrains (24.0, 400);
        p.backLo = 0.001; p.backHi = 0.01;
        rnd::RandGranular g;
        g.setParams (p);
        g.prepare (sr);
        double worstAhead = -1e9;
        for (int i = 0; i < (int) sr * 5; ++i)
        {
            double l = 0.3 * std::sin (2 * rnd::kPi * 220 * i / sr), r = l;
            g.process (l, r, idle);
            worstAhead = std::max (worstAhead, g.grainReadPos (0) + 2.0 - (double) g.writeHead());
        }
        check (worstAhead < 0.0, "vitesse x4 : la tête de lecture reste derrière la tête d'écriture (marge en échantillons)", -worstAhead);
    }

    // 5b) gel activé pendant un grain qui lit en avant (x2) : jamais au-delà de la tête d'écriture figée
    {
        auto p = fixedGrains (12.0, 1500);
        p.backLo = p.backHi = 0.02;
        rnd::RandGranular g;
        g.setParams (p);
        g.prepare (sr);
        double worstAhead = -1e9;
        for (int i = 0; i < (int) sr * 4; ++i)
        {
            if (i == (int) (1.6 * sr)) { p.freeze = true; g.setParams (p); }
            double l = 0.3 * std::sin (2 * rnd::kPi * 220 * i / sr), r = l;
            g.process (l, r, idle);
            worstAhead = std::max (worstAhead, g.grainReadPos (0) + 2.0 - (double) g.writeHead());
        }
        check (worstAhead < 0.0, "gel en cours de grain (x2) : la lecture s'arrête avant la tête d'écriture figée", -worstAhead);
    }

    // 6) jonctions : grains aléatoires (vitesses, sens, enveloppes), Lissage 10 ms : sauts aux jonctions vs dans les grains
    {
        rnd::GranularParams p;
        p.clock.durlo = 60; p.clock.durhi = 300; p.clock.smoothMs = 10;
        p.envelope = rnd::EnvFlat;  // l'enveloppe plate est le cas le plus exigeant pour les jonctions
        rnd::RandGranular g;
        g.setParams (p);
        g.prepare (sr);
        double prev = 0, jJ = 0, jS = 0;
        int64_t last = 0;
        int since = 1 << 20;
        const int fade = (int) (0.010 * sr) + 4;
        for (int i = 0; i < (int) sr * 8; ++i)
        {
            double l = 0.3 * std::sin (2 * rnd::kPi * 196 * i / sr), r = l;
            g.process (l, r, idle);
            if (g.eventCount (0) != last) { last = g.eventCount (0); since = 0; }
            const double j = std::fabs (l - prev);
            if (i > (int) (2.1 * sr)) (since < fade ? jJ : jS) = std::max (since < fade ? jJ : jS, j);
            prev = l;
            ++since;
        }
        std::printf ("  grains aléatoires, Lissage 10 ms : saut max aux jonctions %.4f, dans les grains %.4f\n", jJ, jS);
        check (jJ <= jS * 1.1, "jonctions : pas de clic (saut aux jonctions <= saut dans les grains)", jJ / jS);
    }

    // 7) couches : 1 et 4 couches ont un niveau comparable (normalisation 1/sqrt(n))
    {
        double lv[2];
        int idx = 0;
        for (int nl : { 1, 4 })
        {
            rnd::GranularParams p;
            p.layers = nl;
            p.envelope = rnd::EnvFlat; p.gainLo = p.gainHi = 0; p.reverseProb = 0;
            rnd::RandGranular g;
            g.setParams (p);
            g.prepare (sr);
            uint32_t s = 1;
            double e = 0;
            for (int i = 0; i < (int) sr * 6; ++i)
            {
                s = s * 1664525u + 1013904223u;
                double l = 0.2 * ((double) (s >> 8) / 8388608.0 - 1.0), r = l;  // bruit blanc
                g.process (l, r, idle);
                if (i > 3 * sr) e += l * l;
            }
            lv[idx++] = 10 * std::log10 (e / (3 * sr));
        }
        std::printf ("  niveau : 1 couche %.1f dB, 4 couches %.1f dB\n", lv[0], lv[1]);
        check (std::fabs (lv[1] - lv[0]) < 3.0, "couches : 4 couches au niveau d'une (à 3 dB près)", lv[1] - lv[0]);
    }

    // 8) reproductibilité et réglages extrêmes
    {
        auto render = [] ()
        {
            rnd::GranularParams p;
            p.layers = 3;
            rnd::RandGranular g;
            g.setParams (p);
            g.prepare (sr);
            std::vector<double> y;
            for (int i = 0; i < (int) sr * 3; ++i) { double l = 0.3 * std::sin (i * 0.03), r = l; g.process (l, r, idle); y.push_back (l); }
            return y;
        };
        check (render() == render(), "Graine fixe : deux rendus identiques (3 couches)", 0);

        rnd::RandGranular g;
        g.prepare (44100.0);
        std::mt19937 rr (3);
        std::uniform_real_distribution<double> u (0, 1);
        bool finite = true;
        double peak = 0;
        for (int i = 0; i < 44100 * 6; ++i)
        {
            if (i % 2205 == 0)
            {
                rnd::GranularParams p;
                p.clock.mode = (int) (u (rr) * 2.99) == 1 ? 0 : (int) (u (rr) * 2.99);
                p.clock.durlo = 1 + 3000 * u (rr); p.clock.durhi = 1 + 3000 * u (rr); p.clock.smoothMs = 500 * u (rr);
                p.backLo = 10 * u (rr); p.backHi = 10 * u (rr);
                p.speedLo = -36 + 72 * u (rr); p.speedHi = -36 + 72 * u (rr); p.harmonic = u (rr) > 0.5;
                p.reverseProb = 100 * u (rr); p.envelope = (int) (u (rr) * 4.99);
                p.gainLo = -60 + 72 * u (rr); p.gainHi = -60 + 72 * u (rr); p.silenceProb = 100 * u (rr);
                p.layers = 1 + (int) (u (rr) * 3.99); p.freeze = u (rr) > 0.7; p.mix = 100 * u (rr);
                g.setParams (p);
            }
            rnd::EventContext c;
            c.onset = u (rr) > 0.999;
            double l = (u (rr) * 2 - 1), r = std::sin (i * 0.01);
            g.process (l, r, c);
            finite = finite && std::isfinite (l) && std::isfinite (r);
            peak = std::max (peak, std::fabs (l));
        }
        check (finite, "réglages extrêmes changés toutes les 50 ms (gel, 4 couches, x8...) : pas de NaN", peak);
    }

    // 9) CPU : 4 couches stéréo
    {
        rnd::GranularParams p;
        p.layers = 4; p.clock.durlo = 30; p.clock.durhi = 120;
        rnd::RandGranular g;
        g.setParams (p);
        g.prepare (sr);
        double acc = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int) sr * 10; ++i) { double l = 0.3 * std::sin (i * 0.05), r = l; g.process (l, r, idle); acc += l; }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  CPU granulaire 4 couches stéréo : %.2f %% d'un coeur  [%g]\n", 100.0 * sec / 10.0, acc);
    }
    return failures == 0 ? 0 : 1;
}
