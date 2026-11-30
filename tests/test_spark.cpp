// Tests du moteur RandSpark : déterminisme, bornes, sens des fragments (envers / endroit), cris sans entrée,
// voix humanoïde (toutes les sources), mode tempo calé sur la grille, coût de calcul.
#include "../engine/RandSpark.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace rnd;

static int failures = 0;
static void check (bool ok, const char* what, double v = 0)
{
    std::printf ("%-60s %s  (%g)\n", what, ok ? "OK" : "ECHEC", v);
    if (! ok) ++failures;
}

// guitare de synthèse : notes pincées toutes les 0,5 s
static double guitar (long n, double sr)
{
    static const double f[] = { 110.0, 146.83, 196.0, 246.94, 329.63, 196.0 };
    const long len = (long) (0.5 * sr);
    const int k = (int) ((n / len) % 6);
    const double t = (double) (n % len) / sr;
    const double ph = std::fmod (t * f[k], 1.0);
    return 0.3 * std::exp (-t * 4.0) * (2.0 * ph - 1.0);
}

struct Stats { double peak = 0, rms = 0; bool finite = true; };

static Stats run (RandSpark& e, const SparkParams& p, double sr, double sec, double (*in) (long, double), std::vector<double>* outL = nullptr,
                  SparkContext ctx = {}, bool rawSparks = false)
{
    e.setParams (p);
    Stats s;
    double sum = 0;
    const long N = (long) (sec * sr);
    for (long n = 0; n < N; ++n)
    {
        const double x = in ? in (n, sr) : 0.0;
        double l, r;
        if (ctx.playing) ctx.ppq += ctx.bpm / 60.0 / sr;
        e.process (x, x, l, r, ctx);
        if (! std::isfinite (l) || ! std::isfinite (r)) s.finite = false;
        s.peak = std::max (s.peak, std::max (std::fabs (l), std::fabs (r)));
        sum += l * l + r * r;
        if (outL) outL->push_back (rawSparks ? e.sparksSum() : l);
    }
    s.rms = std::sqrt (sum / (2.0 * (double) N));
    return s;
}

static double db (double v) { return 20.0 * std::log10 (std::max (v, 1e-12)); }

int main()
{
    const double sr = 48000.0;
    // 1. déterminisme
    {
        SparkParams p;
        RandSpark a, b;
        a.prepare (sr); b.prepare (sr);
        std::vector<double> oa, ob;
        run (a, p, sr, 8.0, guitar, &oa);
        run (b, p, sr, 8.0, guitar, &ob);
        double maxd = 0;
        for (size_t i = 0; i < oa.size(); ++i) maxd = std::max (maxd, std::fabs (oa[i] - ob[i]));
        check (maxd == 0.0, "même graine : sortie identique au bit près", maxd);
        SparkParams q = p; q.seed = 2;
        RandSpark c; c.prepare (sr);
        std::vector<double> oc;
        run (c, q, sr, 8.0, guitar, &oc);
        double diff = 0;
        for (size_t i = 0; i < oa.size(); ++i) diff += std::fabs (oa[i] - oc[i]);
        check (diff > 1.0, "graine différente : sortie différente", diff);
    }
    // 2. réglages par défaut : bornes, niveau
    {
        SparkParams p;
        RandSpark e; e.prepare (sr);
        const auto s = run (e, p, sr, 10.0, guitar);
        check (s.finite, "défaut : sortie finie");
        check (s.peak <= 1.0, "défaut : crête <= 0 dBFS", db (s.peak));
        check (db (s.rms) > -40.0 && db (s.rms) < -6.0, "défaut : RMS entre -40 et -6 dBFS", db (s.rms));
    }
    // 3. sens des fragments : rampe lente en entrée ; à l'envers la sortie descend, à l'endroit elle monte
    {
        auto ramp = [] (long n, double fs) { return 0.4 * std::fmod ((double) n / fs * 0.25, 1.0) - 0.2; };
        for (int rev = 0; rev < 2; ++rev)
        {
            SparkParams p;
            p.cOn = false; p.vOn = false; p.mix = 100; p.sReverse = rev ? 100 : 0; p.sPitchLo = p.sPitchHi = 0;
            p.sHarm = false; p.sStutter = 1; p.sCrush = 0; p.sDecay = 0; p.mDepth = 0; p.width = 100;
            p.sLenLo = 40; p.sLenHi = 40; p.sRate = 6; p.sBurst = 0;
            RandSpark e; e.prepare (sr);
            std::vector<double> o;
            run (e, p, sr, 12.0, ramp, &o, {}, true);
            long up = 0, down = 0;
            for (size_t i = 1; i < o.size(); ++i)
            {
                const double d = o[i] - o[i - 1];
                if (std::fabs (d) > 1e-7 && std::fabs (d) < 2e-5) (d > 0 ? up : down)++;   // pente de la rampe, hors sauts et fondus
            }
            const double frac = (double) (rev ? down : up) / (double) std::max (1L, up + down);
            check (frac > 0.9, rev ? "envers : la rampe est lue en descendant" : "endroit : la rampe est lue en montant", frac);
        }
    }
    // 4. cris seuls, sans entrée
    {
        SparkParams p;
        p.sOn = false; p.vOn = false; p.mix = 100; p.cRate = 3;
        RandSpark e; e.prepare (sr);
        const auto s = run (e, p, sr, 6.0, nullptr);
        check (s.finite && s.peak <= 1.0 && db (s.rms) > -45.0, "cris sans entrée : audibles et bornés", db (s.rms));
    }
    // 5. voix humanoïde : chaque source
    for (int src = 0; src < 4; ++src)
    {
        SparkParams p;
        p.vSource = src;
        RandSpark e; e.prepare (sr);
        const auto s = run (e, p, sr, 6.0, guitar);
        char t[96];
        std::snprintf (t, sizeof t, "voix, source %d : finie, bornée, non muette", src);
        check (s.finite && s.peak <= 1.0 && db (s.rms) > -50.0, t, db (s.rms));
    }
    // 6. mode tempo : les étincelles partent sur la grille (1/16 à 120 bpm = 125 ms)
    {
        SparkParams p;
        p.mode = 1; p.grid = 1; p.sRate = 6; p.sBurst = 0; p.cOn = false; p.mDepth = 0;
        RandSpark e; e.prepare (sr);
        SparkContext ctx; ctx.playing = true; ctx.bpm = 120;
        run (e, p, sr, 10.0, guitar, nullptr, ctx);
        SparkUiEvent ev[256];
        uint32_t last = 0;
        const int n = e.uiEvents().read (last, ev, 256);
        int onGrid = 0, sparksN = 0;
        for (int i = 0; i < n; ++i)
            if (ev[i].kind < 2)
            {
                ++sparksN;
                const double ph = std::fmod (ev[i].time, 0.125);
                if (ph < 0.0015 || ph > 0.125 - 0.0015) ++onGrid;
            }
        check (sparksN > 20 && onGrid == sparksN, "tempo : toutes les étincelles sur la grille (± 1,5 ms)", sparksN > 0 ? (double) onGrid / sparksN : 0);
    }
    // 7. mode attaque : pas d'étincelle sans attaque
    {
        SparkParams p;
        p.mode = 2; p.cOn = false;
        RandSpark e; e.prepare (sr);
        run (e, p, sr, 3.0, nullptr);
        SparkUiEvent ev[256];
        uint32_t last = 0;
        const int n0 = e.uiEvents().read (last, ev, 256);
        run (e, p, sr, 5.0, guitar);
        const int n1 = e.uiEvents().read (last, ev, 256);
        check (n0 == 0 && n1 >= 6, "attaque : rien sur le silence, des étincelles sur les notes", n1);
    }
    // 8. coût de calcul
    {
        SparkParams p;
        p.sRate = 20; p.sBurst = 100; p.cRate = 4; p.vBands = 32;
        RandSpark e; e.prepare (sr);
        const auto t0 = std::chrono::steady_clock::now();
        run (e, p, sr, 20.0, guitar);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        check (s < 20.0 * 0.25, "CPU (densité max, 32 bandes) < 25 % d'un cœur", 100.0 * s / 20.0);
    }
    std::printf (failures == 0 ? "TOUT OK\n" : "%d ECHEC(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
