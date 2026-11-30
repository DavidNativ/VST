// Tests de la distorsion aléatoire (RandGuitar 2a) et du suréchantillonneur.
#include "../engine/RandDistortion.h"
#include "../engine/RandOnset.h"
#include "guitar_synth.h"

#include <chrono>
#include <complex>
#include <cstdio>
#include <string>

static int failures = 0;
static void check (bool ok, const std::string& what, double v)
{
    std::printf ("%-70s %s  (%.4g)\n", what.c_str(), ok ? "OK  " : "ECHEC", v);
    if (! ok) ++failures;
}

// DFT d'un bloc (fenêtre de Blackman-Harris 4 termes), puissance par bin
static std::vector<double> spectrum (const std::vector<double>& x, size_t off, int n)
{
    std::vector<std::complex<double>> a ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double t = 2 * rnd::kPi * i / n;
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        a[(size_t) i] = x[off + (size_t) i] * w;
    }
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[(size_t) i], a[(size_t) j]);
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const auto wl = std::polar (1.0, -2 * rnd::kPi / len);
        for (int i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0);
            for (int k = 0; k < len / 2; ++k, w *= wl)
            {
                auto u = a[(size_t) (i + k)], v = a[(size_t) (i + k + len / 2)] * w;
                a[(size_t) (i + k)] = u + v; a[(size_t) (i + k + len / 2)] = u - v;
            }
        }
    }
    std::vector<double> p ((size_t) n / 2);
    for (int k = 0; k < n / 2; ++k) p[(size_t) k] = std::norm (a[(size_t) k]);
    return p;
}

static double rms (const std::vector<double>& x, size_t a, size_t b)
{
    double s = 0;
    for (size_t i = a; i < b; ++i) s += x[i] * x[i];
    return std::sqrt (s / (double) (b - a));
}

static rnd::DistortionParams only (int family, double dlo, double dhi)
{
    rnd::DistortionParams p;
    for (auto& w : p.weights) w = 0.0;
    p.weights[family] = 100.0;
    p.driveLo = dlo; p.driveHi = dhi;
    return p;
}

int main()
{
    const double sr = 48000.0;
    const rnd::EventContext idle;

    // 1) suréchantillonneur : latence exacte, bande passante, réjection
    for (int F : { 1, 2, 4 })
    {
        rnd::Oversampler up, dn;
        up.prepare (F); dn.prepare (F);
        // réponse impulsionnelle : maximum à 28 échantillons
        std::vector<double> ir (200);
        for (int i = 0; i < 200; ++i)
        {
            double u[4];
            up.up (i == 0 ? 1.0 : 0.0, u);
            ir[(size_t) i] = dn.down (u);
        }
        int pk = 0;
        for (int i = 1; i < 200; ++i) if (std::fabs (ir[(size_t) i]) > std::fabs (ir[(size_t) pk])) pk = i;
        // bande passante : sinus 1 kHz et 0,4·fs, gain mesuré
        auto gainAt = [&] (double f)
        {
            rnd::Oversampler a, b; a.prepare (F); b.prepare (F);
            double si = 0, so = 0;
            for (int i = 0; i < 20000; ++i)
            {
                const double x = std::sin (2 * rnd::kPi * f * i / sr);
                double u[4]; a.up (x, u);
                const double y = b.down (u);
                if (i > 2000) { si += x * x; so += y * y; }
            }
            return 10 * std::log10 (so / si);
        };
        const double g1 = gainAt (1000), g2 = gainAt (0.4 * sr);
        std::printf ("  suréchantillonnage x%d : pic de la réponse à %d échantillons ; gain 1 kHz %+.3f dB, 19,2 kHz %+.2f dB\n", F, pk, g1, g2);
        check (pk == rnd::Oversampler::kLatency, "x" + std::to_string (F) + " : latence exacte de 28 échantillons", pk);
        check (std::fabs (g1) < 0.01 && g2 > -1.0, "x" + std::to_string (F) + " : bande passante plate (1 kHz) et < 1 dB de perte à 0,4·fs", g2);
    }

    // 2) repliement : sinus 4,1 kHz, écrêtage dur +24 dB, énergie hors harmoniques
    {
        double aliasDb[3];
        int idx = 0;
        for (int F : { 1, 2, 4 })
        {
            rnd::RandDistortion d;
            auto p = only (rnd::DistHard, 24, 24);
            p.levelComp = false;
            p.clock.durlo = p.clock.durhi = 60000;
            p.toneLo = p.toneHi = 20000;
            d.setParams (p);
            d.prepare (sr, F);
            const int n = 1 << 15;
            std::vector<double> y ((size_t) n + 4096);
            const double f0 = 4100.0;
            for (size_t i = 0; i < y.size(); ++i)
            {
                double l = 0.5 * std::sin (2 * rnd::kPi * f0 * i / sr), r = l;
                d.process (l, r, idle);
                y[i] = l;
            }
            const auto sp = spectrum (y, 4096, n);
            double harm = 0, alias = 0;
            for (int k = 1; k < n / 2; ++k)
            {
                const double f = k * sr / n;
                const double nearest = std::round (f / f0) * f0;
                (std::fabs (f - nearest) < 60.0 ? harm : alias) += sp[(size_t) k];
            }
            aliasDb[idx++] = 10 * std::log10 (alias / harm);
        }
        std::printf ("  écrêtage dur +24 dB sur sinus 4,1 kHz : repliement %.1f dB (Dirty x1), %.1f dB (x2), %.1f dB (x4)\n", aliasDb[0], aliasDb[1], aliasDb[2]);
        check (aliasDb[1] < aliasDb[0] - 6 && aliasDb[2] < aliasDb[1] - 6, "repliement : x2 et x4 réduisent chacun d'au moins 6 dB", aliasDb[2]);
    }

    // 3) Silence seul : la sortie est le signal sec (retardé de 28)
    for (int F : { 1, 4 })
    {
        rnd::RandDistortion d;
        auto p = only (rnd::DistSilence, 0, 0);
        d.setParams (p);
        d.prepare (sr, F);
        double err = 0, sig = 0;
        std::vector<double> x (20000);
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.3 * std::sin (2 * rnd::kPi * 330 * i / sr) + 0.1 * std::sin (2 * rnd::kPi * 2500 * i / sr);
        for (size_t i = 0; i < x.size(); ++i)
        {
            double l = x[i], r = x[i];
            d.process (l, r, idle);
            if (i > 2000) { const double e = l - x[i - 28]; err += e * e; sig += x[i - 28] * x[i - 28]; }
        }
        const double db = 10 * std::log10 (err / sig + 1e-30);
        check (db < (F == 1 ? -200 : -60), "Silence seul (x" + std::to_string (F) + ") : sortie = signal sec retardé de 28 (écart dB)", db);
    }

    // 4) jonctions : sinus 220 Hz, événements de 30 à 80 ms, familles variées ;
    //    saut max aux jonctions (pendant les fondus) comparé au saut max à l'intérieur des événements
    for (double smoothMs : { 0.0, 10.0 })
    {
        rnd::RandDistortion d;
        rnd::DistortionParams p;
        p.clock.durlo = 30; p.clock.durhi = 80;
        p.clock.smoothMs = smoothMs;
        d.setParams (p);
        d.prepare (sr, 4);
        double prev = 0, jJ = 0, jS = 0;
        int64_t last = 0;
        int sinceStart = 1 << 20;
        const int fadeLen = (int) (std::max (2.0, smoothMs) * 0.001 * sr) + 28 + 8;  // + latence du suréchantillonnage
        for (int i = 0; i < (int) sr * 4; ++i)
        {
            double l = 0.25 * std::sin (2 * rnd::kPi * 220 * i / sr), r = l;
            d.process (l, r, idle);
            if (d.eventCount() != last) { last = d.eventCount(); sinceStart = 0; }
            const double j = std::fabs (l - prev);
            if (i > 2000) (sinceStart < fadeLen ? jJ : jS) = std::max (sinceStart < fadeLen ? jJ : jS, j);
            prev = l;
            ++sinceStart;
        }
        std::printf ("  Lissage %2.0f ms : saut max aux jonctions %.4f, dans les événements %.4f\n", smoothMs, jJ, jS);
        check (jJ <= jS * 1.05, "jonctions (Lissage " + std::to_string ((int) smoothMs) + " ms) : pas de saut au-delà de ceux des courbes", jJ / jS);
    }

    // 5) compensation de niveau : guitare de synthèse, chaque famille seule, drive 6-30 dB
    {
        gtr::String s (sr);
        std::mt19937 rng (3);
        std::vector<double> g;
        for (int k = 0; k < 8; ++k)
        {
            s.pluck (40 + 5 * k, 0.4, rng);
            for (int i = 0; i < (int) (0.5 * sr); ++i) g.push_back (s.tick());
        }
        double m = 0;
        for (double v : g) m = std::max (m, std::fabs (v));
        for (auto& v : g) v *= 0.4 / m;
        const char* names[] = { "tanh", "écrêtage", "wavefolder", "asymétrique", "redresseur", "bits/fréquence" };
        double worst = 0;
        std::string line = "  niveau vs guitare (compensation On / Off) :";
        for (int fam = 0; fam < 6; ++fam)
        {
            double db[2];
            for (int comp = 0; comp < 2; ++comp)
            {
                rnd::RandDistortion d;
                auto p = only (fam, 6, 30);
                p.levelComp = comp == 0;
                p.clock.durlo = 80; p.clock.durhi = 300;
                d.setParams (p);
                d.prepare (sr, 2);
                std::vector<double> y (g.size());
                for (size_t i = 0; i < g.size(); ++i) { double l = g[i], r = l; d.process (l, r, idle); y[i] = l; }
                db[comp] = 20 * std::log10 (rms (y, 28, y.size()) / rms (g, 0, g.size() - 28));
            }
            worst = std::max (worst, std::fabs (db[0]));
            char b[96];
            std::snprintf (b, sizeof b, " %s %+.1f / %+.1f dB ;", names[fam], db[0], db[1]);
            line += b;
        }
        std::printf ("%s\n", line.c_str());
        check (worst < 3.0, "compensation de niveau : chaque famille à moins de 3 dB de la guitare", worst);
    }

    // 6) mode Tempo : jonctions exactement sur la grille (1/16 à 120 bpm), transport en lecture
    {
        rnd::RandDistortion d;
        rnd::DistortionParams p;
        p.clock.mode = 1; p.clock.grid = 1; p.clock.durlo = 50; p.clock.durhi = 1000;
        d.setParams (p);
        d.prepare (sr, 1);
        rnd::EventContext c;
        c.playing = true; c.bpm = 120;
        const double ppqPerSample = c.bpm / 60.0 / sr;
        int64_t last = 0;
        double worstOff = 0;
        int events = 0;
        for (int i = 0; i < (int) sr * 10; ++i)
        {
            c.ppq = 3.37 + i * ppqPerSample;  // démarrage hors grille
            double l = 0, r = 0;
            d.process (l, r, c);
            if (d.eventCount() != last)
            {
                last = d.eventCount();
                ++events;
                const double off = (c.ppq - std::round (c.ppq / 0.25) * 0.25) / ppqPerSample;  // en échantillons
                worstOff = std::max (worstOff, std::fabs (off));
            }
        }
        std::printf ("  Tempo 1/16 à 120 bpm : %d événements en 10 s, écart max à la grille %.2f échantillon\n", events, worstOff);
        check (events > 10 && worstOff <= 1.0, "Tempo : chaque jonction à moins d'un échantillon de la grille", worstOff);
    }

    // 7) mode Attaque : un événement par coup de médiator
    {
        gtr::String s (sr);
        std::mt19937 rng (5);
        std::vector<double> g;
        const int plucks = 12;
        for (int k = 0; k < plucks; ++k)
        {
            s.pluck (45 + (k * 7) % 24, 0.3 + 0.2 * (k % 3), rng);
            for (int i = 0; i < (int) (0.3 * sr); ++i) g.push_back (s.tick());
        }
        double m = 0;
        for (double v : g) m = std::max (m, std::fabs (v));
        for (auto& v : g) v *= 0.4 / m;
        rnd::RandDistortion d;
        rnd::DistortionParams p;
        p.clock.mode = 2;
        d.setParams (p);
        d.prepare (sr, 1);
        rnd::OnsetDetector od;
        od.prepare (sr);
        od.setRatio (1.35);  // sensibilité par défaut de RandGuitar
        int64_t before = 0;
        for (size_t i = 0; i < g.size(); ++i)
        {
            rnd::EventContext c;
            c.onset = od.push (g[i], std::pow (10.0, -45.0 / 20.0));
            double l = g[i], r = l;
            d.process (l, r, c);
            if (i == 0) before = d.eventCount();
        }
        const int64_t ev = d.eventCount() - before;
        std::printf ("  Attaque : %lld événements pour %d coups de médiator\n", (long long) ev, plucks);
        check (ev == plucks, "Attaque : un événement par coup de médiator (y compris coups doux après une note forte)", (double) ev);
        // note tenue avec vibrato et bend : pas d'attaque parasite
        gtr::String t (sr);
        std::vector<double> v;
        t.pluck (64, 0.5, rng, 0.6, 0.9985);
        for (int i = 0; i < (int) (2.0 * sr); ++i)
        {
            const double s2 = i / sr;
            t.setPitch (64 + 0.4 * std::sin (2 * rnd::kPi * 6 * s2) + (s2 > 1 ? 2 * (s2 - 1) : 0));
            v.push_back (t.tick());
        }
        double mv = 0;
        for (double x : v) mv = std::max (mv, std::fabs (x));
        rnd::OnsetDetector o2;
        o2.prepare (sr);
        o2.setRatio (1.35);
        int c2 = 0;
        for (double x : v) c2 += o2.push (x * 0.4 / mv, std::pow (10.0, -45.0 / 20.0));
        check (c2 == 1, "Attaque : note tenue avec vibrato et bend -> une seule attaque", c2);
    }

    // 8) reproductibilité (Graine fixe) et réglages extrêmes
    {
        auto render = [&] (bool resetMid)
        {
            rnd::RandDistortion d;
            rnd::DistortionParams p;
            p.clock.durlo = 20; p.clock.durhi = 200;
            d.setParams (p);
            d.prepare (sr, 2);
            std::vector<double> y;
            for (int i = 0; i < 48000; ++i)
            {
                if (resetMid && i == 24000) d.resetEvents();
                double l = 0.3 * std::sin (2 * rnd::kPi * 196 * i / sr), r = l;
                d.process (l, r, idle);
                y.push_back (l);
            }
            return y;
        };
        const auto a = render (false), b = render (false);
        check (a == b, "Graine fixe : deux rendus identiques", 0);

        rnd::RandDistortion d;
        d.prepare (44100.0, 4);
        bool finite = true;
        double peak = 0;
        std::mt19937 rr (11);
        std::uniform_real_distribution<double> u (0, 1);
        for (int i = 0; i < 44100 * 3; ++i)
        {
            if (i % 2205 == 0)
            {
                rnd::DistortionParams p;
                for (auto& w : p.weights) w = 100 * u (rr);
                p.driveLo = -12 + 72 * u (rr); p.driveHi = -12 + 72 * u (rr);
                p.biasMax = 100 * u (rr); p.toneLo = 20 + 20000 * u (rr); p.toneHi = 20 + 20000 * u (rr);
                p.clock.durlo = 1 + 500 * u (rr); p.clock.durhi = 1 + 500 * u (rr); p.clock.smoothMs = 500 * u (rr);
                p.mix = 100 * u (rr); p.outDb = -24 + 36 * u (rr); p.levelComp = u (rr) > 0.5;
                d.setParams (p);
            }
            double l = (u (rr) * 2 - 1) * 1.5, r = std::sin (i * 0.01) * 4.0;
            d.process (l, r, idle);
            finite = finite && std::isfinite (l) && std::isfinite (r);
            peak = std::max (peak, std::fabs (l));
        }
        check (finite, "réglages extrêmes changés toutes les 50 ms, entrée hors plage : pas de NaN", peak);
    }

    // 9) CPU : stéréo, x4, événements fréquents
    for (int F : { 1, 4 })
    {
        rnd::RandDistortion d;
        rnd::DistortionParams p;
        p.clock.durlo = 20; p.clock.durhi = 100; p.clock.smoothMs = 10;
        d.setParams (p);
        d.prepare (sr, F);
        double acc = 0;
        const int n = (int) sr * 10;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) { double l = 0.3 * std::sin (i * 0.05), r = l; d.process (l, r, idle); acc += l; }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  CPU distorsion stéréo x%d : %.2f %% d'un coeur  [%g]\n", F, 100.0 * sec / 10.0, acc);
    }
    return failures == 0 ? 0 : 1;
}
