// Tests du vocodeur : planéité et niveau (bruit blanc), transfert de formants (voyelle synthétique),
// décalage de formants, silence, NaN, porteuse RandSynth, CPU.
#include "../engine/RandSynth.h"
#include "../engine/RandVocoder.h"

#include <chrono>
#include <complex>
#include <cstdio>
#include <random>
#include <vector>

static int failures = 0;
static void check (bool ok, const char* what, double v)
{
    std::printf ("%-62s %s  (%.4g)\n", what, ok ? "OK  " : "ECHEC", v);
    if (! ok) ++failures;
}

// ---------------------------------------------------------------- analyse spectrale (FFT radix 2, moyennée, Hann)
static std::vector<double> psd (const std::vector<double>& x, int n = 8192)
{
    std::vector<double> acc ((size_t) n / 2, 0.0);
    int frames = 0;
    for (size_t off = 0; off + (size_t) n <= x.size(); off += (size_t) n / 2, ++frames)
    {
        std::vector<std::complex<double>> a ((size_t) n);
        for (int i = 0; i < n; ++i)
            a[(size_t) i] = x[off + (size_t) i] * (0.5 - 0.5 * std::cos (2 * rnd::kPi * i / n));
        for (int i = 1, j = 0; i < n; ++i)
        {
            int bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[(size_t) i], a[(size_t) j]);
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            const auto w = std::polar (1.0, -2 * rnd::kPi / len);
            for (int i = 0; i < n; i += len)
            {
                std::complex<double> wk (1.0);
                for (int k = 0; k < len / 2; ++k, wk *= w)
                {
                    auto u = a[(size_t) (i + k)], v = a[(size_t) (i + k + len / 2)] * wk;
                    a[(size_t) (i + k)] = u + v;
                    a[(size_t) (i + k + len / 2)] = u - v;
                }
            }
        }
        for (int k = 0; k < n / 2; ++k) acc[(size_t) k] += std::norm (a[(size_t) k]);
    }
    for (auto& v : acc) v /= std::max (1, frames);
    return acc;
}

// niveau moyen (dB) dans une bande de fréquences
static double bandDb (const std::vector<double>& p, double sr, double f0, double f1)
{
    const int n = (int) p.size() * 2;
    double s = 0; int c = 0;
    for (int k = (int) (f0 * n / sr); k <= (int) (f1 * n / sr) && k < (int) p.size(); ++k) { s += p[(size_t) k]; ++c; }
    return 10.0 * std::log10 (s / std::max (1, c) + 1e-30);
}

static double rms (const std::vector<double>& x, size_t from = 0)
{
    double s = 0;
    for (size_t i = from; i < x.size(); ++i) s += x[i] * x[i];
    return std::sqrt (s / (double) (x.size() - from));
}

// voyelle « a » : impulsions à f0 passées dans 3 résonateurs (formants 700 / 1220 / 2600 Hz)
static std::vector<double> vowel (int n, double sr, double f0, double scale = 1.0)
{
    struct Res { double b0, a1, a2, y1 = 0, y2 = 0; };
    auto mk = [&] (double f, double bw) {
        const double r = std::exp (-rnd::kPi * bw / sr);
        return Res { 1.0 - r, -2 * r * std::cos (2 * rnd::kPi * f * scale / sr), r * r };
    };
    Res rs[3] = { mk (700, 110), mk (1220, 120), mk (2600, 160) };
    std::vector<double> x ((size_t) n);
    double ph = 0;
    for (int i = 0; i < n; ++i)
    {
        ph += f0 / sr;
        double e = 0;
        if (ph >= 1) { ph -= 1; e = 1; }
        double y = 0;
        for (auto& r : rs)
        {
            const double v = r.b0 * e - r.a1 * r.y1 - r.a2 * r.y2;
            r.y2 = r.y1; r.y1 = v;
            y += v;
        }
        x[(size_t) i] = y;
    }
    const double k = 0.2 / rms (x);
    for (auto& v : x) v *= k;
    return x;
}

// enveloppe spectrale en tiers d'octave (dB), de 200 Hz à 5 kHz
static std::vector<double> envelope (const std::vector<double>& x, double sr)
{
    const auto p = psd (x);
    std::vector<double> e;
    for (double f = 200; f < 5000; f *= std::pow (2.0, 1.0 / 3.0))
        e.push_back (bandDb (p, sr, f / std::pow (2.0, 1.0 / 6.0), f * std::pow (2.0, 1.0 / 6.0)));
    return e;
}

static double corr (const std::vector<double>& a, const std::vector<double>& b)
{
    double ma = 0, mb = 0;
    for (size_t i = 0; i < a.size(); ++i) { ma += a[i]; mb += b[i]; }
    ma /= (double) a.size(); mb /= (double) b.size();
    double sab = 0, saa = 0, sbb = 0;
    for (size_t i = 0; i < a.size(); ++i) { sab += (a[i] - ma) * (b[i] - mb); saa += (a[i] - ma) * (a[i] - ma); sbb += (b[i] - mb) * (b[i] - mb); }
    return sab / std::sqrt (saa * sbb);
}

static std::vector<double> run (rnd::RandVocoder& v, const std::vector<double>& m, const std::vector<double>& cl,
                                const std::vector<double>& cr)
{
    std::vector<double> out (m.size());
    for (size_t i = 0; i < m.size(); ++i)
    {
        double l, r;
        v.process (m[i], cl[i], cr[i], l, r);
        out[i] = l;
    }
    return out;
}

int main()
{
    const double sr = 48000.0;
    const int n = (int) sr * 4;
    std::mt19937 rng (1);
    std::normal_distribution<double> nd (0.0, 1.0);
    auto noise = [&] (double sigma) { std::vector<double> x ((size_t) n); for (auto& v : x) v = sigma * nd (rng); return x; };

    // 1) bruit blanc / bruit blanc : sortie plate entre fmin et fmax, niveau proche de celui du modulateur
    for (int bands : { 8, 16, 32 })
        for (double flat : { 0.0, 70.0 })
        {
            rnd::RandVocoder v;
            v.prepare (sr);
            rnd::VocoderParams p;
            p.enabled = true; p.bands = bands; p.flatten = flat;
            p.autoLevel = false;  // ici on vérifie l'étalonnage fixe ; le niveau auto est testé plus bas
            v.update (p);
            const auto m = noise (0.1), cl = noise (0.3), cr = noise (0.3);
            const auto out = run (v, m, cl, cr);
            const auto ps = psd (out);
            double lo = 1e9, hi = -1e9;
            for (double f = 200; f < 6000; f *= std::pow (2.0, 1.0 / 3.0))
            {
                const double d = bandDb (ps, sr, f / std::pow (2.0, 1.0 / 6.0), f * std::pow (2.0, 1.0 / 6.0));
                lo = std::min (lo, d); hi = std::max (hi, d);
            }
            const double lvl = 20 * std::log10 (rms (out, (size_t) sr / 2) / rms (m));
            char what[128];
            std::snprintf (what, sizeof what, "bruit/bruit, %2d bandes, aplatissement %3.0f %% : ondulation %.1f dB, niveau %+.1f dB", bands, flat, hi - lo, lvl);
            check (hi - lo < (bands == 8 ? 9.0 : 2.5) && std::fabs (lvl) < 1.0, what, hi - lo);
        }

    // 2) voyelle « a » en modulateur, bruit en porteuse : les formants passent dans la sortie
    {
        const auto m = vowel (n, sr, 110.0);
        const auto cl = noise (0.3), cr = noise (0.3);
        for (int bands : { 16, 32 })
        {
            rnd::RandVocoder v;
            v.prepare (sr);
            rnd::VocoderParams p;
            p.enabled = true; p.bands = bands;
            v.update (p);
            const double c = corr (envelope (m, sr), envelope (run (v, m, cl, cr), sr));
            char what[128];
            std::snprintf (what, sizeof what, "voyelle -> sortie, %d bandes : corrélation des enveloppes spectrales", bands);
            check (c > 0.85, what, c);
        }
        // décalage de formants +12 : la sortie ressemble à une voyelle aux formants doublés
        rnd::RandVocoder v;
        v.prepare (sr);
        rnd::VocoderParams p;
        p.enabled = true; p.bands = 32; p.formant = 12;
        v.update (p);
        const auto out = envelope (run (v, m, cl, cr), sr);
        const double cShift = corr (envelope (vowel (n, sr, 110.0, 2.0), sr), out);
        const double cOrig = corr (envelope (m, sr), out);
        std::printf ("    Formants +12 : corrélation avec la voyelle d'origine %.2f, avec la voyelle à formants x2 %.2f\n", cOrig, cShift);
        check (cShift > cOrig && cShift > 0.7, "Formants +12 : l'enveloppe monte d'une octave", cShift);
    }

    // 3) porteuse RandSynth (drone grave, peu d'harmoniques) : l'aplatissement rend la guitare intelligible
    {
        rnd::RandSynth s;
        s.params().drone = 1; s.params().dvoices = 2; s.params().dpitch = 36;
        s.prepare (sr);
        std::vector<double> cl ((size_t) n), cr ((size_t) n);
        for (int i = 0; i < n; ++i) s.renderSample (cl[(size_t) i], cr[(size_t) i]);
        const auto m = vowel (n, sr, 110.0);
        double c[2];
        for (int k = 0; k < 2; ++k)
        {
            rnd::RandVocoder v;
            v.prepare (sr);
            rnd::VocoderParams p;
            p.enabled = true; p.bands = 24; p.flatten = k == 0 ? 0 : 70;
            v.update (p);
            c[k] = corr (envelope (m, sr), envelope (run (v, m, cl, cr), sr));
        }
        std::printf ("    porteuse RandSynth (drone C1) : corrélation des enveloppes sans aplatissement %.2f, avec 70 %% %.2f\n", c[0], c[1]);
        check (c[1] > c[0] && c[1] > 0.7, "porteuse RandSynth : l'aplatissement améliore le transfert", c[1]);
    }

    // 3b) guitare de synthèse (Karplus-Strong) + porteuse RandSynth : le niveau auto aligne le vocodé sur la guitare
    {
        const int ng = (int) sr * 12;
        std::vector<double> g ((size_t) ng, 0.0);
        {
            const double notes[] = { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 };
            std::uniform_real_distribution<double> ud (-1.0, 1.0);
            std::vector<double> line;
            size_t pos = 0;
            for (int i = 0; i < ng; ++i)
            {
                if (i % (int) (0.5 * sr) == 0)
                {
                    line.assign ((size_t) (sr / notes[(i / (int) (0.5 * sr)) % 6]), 0.0);
                    for (auto& v : line) v = ud (rng);
                    pos = 0;
                }
                const size_t nx = (pos + 1) % line.size();
                const double y = line[pos];
                line[pos] = 0.996 * 0.5 * (line[pos] + line[nx]);
                pos = nx;
                g[(size_t) i] = 0.3 * y;
            }
        }
        for (double flat : { 0.0, 50.0, 100.0 })
        {
            rnd::RandSynth s;
            s.params().drone = 1;
            s.prepare (sr);
            rnd::RandVocoder v;
            v.prepare (sr);
            rnd::VocoderParams p;
            p.enabled = true; p.flatten = flat;
            v.update (p);
            double sg = 0, so = 0, pk = 0;
            for (int i = 0; i < ng; ++i)
            {
                double l, r;
                s.renderSample (l, r);
                v.process (g[(size_t) i], l, r, l, r);
                if (i >= 5 * (int) sr) { sg += g[(size_t) i] * g[(size_t) i]; so += l * l; pk = std::max (pk, std::fabs (l)); }
            }
            const double d = 10 * std::log10 (so / sg);
            const double crest = 20 * std::log10 (pk / std::sqrt (so / (ng - 5 * sr)));
            char what[128];
            std::snprintf (what, sizeof what, "guitare + porteuse RandSynth, aplatissement %3.0f %% : %+.1f dB vs guitare (crête/RMS %.0f dB)", flat, d, crest);
            check (std::fabs (d) < 2.0, what, d);
        }
    }

    // 4) modulateur silencieux : sortie silencieuse (au bout de la release)
    {
        rnd::RandVocoder v;
        v.prepare (sr);
        rnd::VocoderParams p;
        p.enabled = true;
        v.update (p);
        const auto cl = noise (0.3), cr = noise (0.3);
        std::vector<double> m ((size_t) n, 0.0);
        const auto out = run (v, m, cl, cr);
        const double lvl = 20 * std::log10 (rms (out, (size_t) sr) + 1e-30);
        check (lvl < -90.0, "modulateur silencieux : sortie < -90 dBFS", lvl);
    }

    // 5) réglages extrêmes et changements en cours de route : jamais de NaN
    {
        rnd::RandVocoder v;
        v.prepare (44100.0);
        bool finite = true;
        double peak = 0;
        const auto m = noise (0.5), cl = noise (0.8), cr = noise (0.8);
        for (int i = 0; i < n; ++i)
        {
            if (i % 4410 == 0)
            {
                rnd::VocoderParams p;
                p.enabled = true;
                const int k = i / 4410;
                p.bands = 8 * (1 + k % 4); p.fmin = k % 2 ? 20 : 3000; p.fmax = k % 3 ? 20000 : 50;
                p.width = 0.25 + (k % 5); p.attackMs = k % 2 ? 0.1 : 500; p.releaseMs = k % 3 ? 1 : 2000;
                p.formant = -24 + (k * 7) % 49; p.flatten = (k * 13) % 101; p.sibilance = (k * 31) % 101;
                p.mix = (k * 17) % 101; p.gainDb = -24 + (k * 5) % 49;
                v.update (p);
            }
            double l, r;
            v.process (m[(size_t) i], cl[(size_t) i], cr[(size_t) i], l, r);
            finite = finite && std::isfinite (l) && std::isfinite (r);
            peak = std::max (peak, std::fabs (l));
        }
        check (finite && peak <= 2.0, "réglages extrêmes changés toutes les 100 ms : fini, crête <= 2", peak);
    }

    // 5b) potard Fréq max balayé brutalement 20 kHz <-> 50 Hz : pas d'explosion, pas de clic massif
    {
        rnd::RandVocoder v;
        v.prepare (sr);
        rnd::VocoderParams p;
        p.enabled = true; p.bands = 16; p.fmin = 20;
        const auto m = noise (0.1), cl = noise (0.3), cr = noise (0.3);
        double peak = 0, peakSteady = 0;
        for (int i = 0; i < n; ++i)
        {
            if (i % 512 == 0) { p.fmax = ((i / 9600) % 2) ? 50.0 : 20000.0; v.update (p); }
            double l, r;
            v.process (m[(size_t) i], cl[(size_t) i], cr[(size_t) i], l, r);
            peak = std::max (peak, std::fabs (l));
        }
        {
            rnd::RandVocoder w; w.prepare (sr); p.fmax = 20000; w.update (p);
            for (int i = 0; i < n; ++i) { double l, r; w.process (m[(size_t) i], cl[(size_t) i], cr[(size_t) i], l, r); peakSteady = std::max (peakSteady, std::fabs (l)); }
        }
        std::printf ("    Fréq max 20 kHz <-> 50 Hz toutes les 200 ms : crête %.3f (réglage fixe : %.3f)\n", peak, peakSteady);
        check (peak < 1.0 && peak < 2.5 * peakSteady, "balayage brutal de Fréq max : crête comparable au réglage fixe", peak / peakSteady);
    }

    // 7) sources de pilotage internes (v0.6) et modulation des formants par le LFO
    {
        std::printf ("  sources internes :\n");
        auto mk = [&] (int source, int bands = 16)
        {
            rnd::VocoderParams p;
            p.enabled = true; p.bands = bands; p.flatten = 100; p.autoLevel = false; p.source = source;
            return p;
        };
        // a) niveau : source plate = mode guitare avec un bruit blanc de la puissance de la porteuse
        for (int bands : { 8, 16, 32 })
        {
            double lv[2];
            for (int k = 0; k < 2; ++k)
            {
                rnd::RandVocoder v; v.prepare (sr);
                auto p = mk (k == 0 ? rnd::VocGuitar : rnd::VocFlat, bands); p.flatten = 50; v.update (p);
                const auto m = noise (0.316), c = noise (0.316);
                const auto o = run (v, m, c, c);
                lv[k] = 20 * std::log10 (rms (o, (size_t) (sr * 2)));
            }
            char w[160]; std::snprintf (w, sizeof w, "source plate %d bandes : même niveau qu'en mode guitare (écart %+.2f dB)", bands, lv[1] - lv[0]);
            check (std::fabs (lv[1] - lv[0]) < 1.0, w, lv[1] - lv[0]);
        }
        // b) voyelles : enveloppe de sortie (porteuse bruit blanc) proche de la courbe des formants
        std::vector<std::vector<double>> envs;
        for (int vw = 0; vw < 5; ++vw)
        {
            rnd::RandVocoder v; v.prepare (sr);
            auto p = mk (rnd::VocVowels, 32); p.vowel = 25.0 * vw; p.vowelDepth = 0; v.update (p);
            const auto c = noise (0.316), m = noise (0.0);
            auto o = run (v, m, c, c);
            o.erase (o.begin(), o.begin() + (long) sr);
            envs.push_back (envelope (o, sr));
        }
        double offDiag = 0; int nOff = 0;
        for (int a = 0; a < 5; ++a) for (int b = a + 1; b < 5; ++b) { offDiag = std::max (offDiag, corr (envs[(size_t) a], envs[(size_t) b])); ++nOff; }
        {
            // formants : pic de F1 au bon endroit (A ~600 Hz, I ~250 Hz), F2 de E au-dessus de celui de O
            auto bandOf = [&] (int vw, double f0, double f1)
            {
                rnd::RandVocoder v; v.prepare (sr);
                auto p = mk (rnd::VocVowels, 32); p.vowel = 25.0 * vw; p.vowelDepth = 0; v.update (p);
                const auto c = noise (0.316), m = noise (0.0);
                auto o = run (v, m, c, c); o.erase (o.begin(), o.begin() + (long) sr);
                return bandDb (psd (o), sr, f0, f1);
            };
            const double e2 = bandOf (1, 1400, 1900) - bandOf (1, 650, 900);
            const double o2 = bandOf (3, 1400, 1900) - bandOf (3, 650, 900);
            const double a1 = bandOf (0, 500, 750) - bandOf (0, 200, 300);
            const double i1 = bandOf (2, 500, 750) - bandOf (2, 200, 300);
            std::printf ("    E : bande F2 (1,4-1,9 kHz) %+.1f dB / bande de O : %+.1f dB ; A : F1 haut %+.1f dB, I : %+.1f dB\n", e2, o2, a1, i1);
            check (e2 - o2 > 6.0, "voyelles : F2 de E nettement plus haut que celui de O", e2 - o2);
            check (a1 - i1 > 6.0, "voyelles : F1 de A nettement plus haut que celui de I", a1 - i1);
        }
        check (offDiag < 0.97, "voyelles : enveloppes A E I O U distinctes (corrélation max entre deux)", offDiag);
        // c) LFO des voyelles : le centre de gravité spectral oscille à la vitesse réglée
        {
            rnd::RandVocoder v; v.prepare (sr);
            auto p = mk (rnd::VocVowels, 24); p.vowel = 50; p.vowelDepth = 100; p.vowelRate = 2.0; p.releaseMs = 20; v.update (p);
            const auto c = noise (0.316), m = noise (0.0);
            const auto o = run (v, m, c, c);
            std::vector<double> pos;
            const int hop = (int) (sr * 0.01);
            for (int i = (int) sr; i + hop <= n; i += hop)
            {
                // brillance de la sortie : énergie de la dérivée / énergie (monte avec F2, baisse avec U et O)
                std::vector<double> seg (o.begin() + i, o.begin() + i + hop);
                double hf = 0, lf = 0, z1 = 0;
                for (double x : seg) { const double d = x - z1; z1 = x; hf += d * d; lf += x * x; }
                pos.push_back (std::sqrt (hf / (lf + 1e-20)));
            }
            // autocorrélation : pic vers 0,5 s (50 trames)
            double best = -2; int lag = 0;
            for (int L = 20; L < 80; ++L)
            {
                std::vector<double> a (pos.begin(), pos.end() - L), b (pos.begin() + L, pos.end());
                const double cc = corr (a, b);
                if (cc > best) { best = cc; lag = L; }
            }
            std::printf ("    LFO voyelles 2 Hz : brillance périodique, période mesurée %.2f s (corrélation %.2f)\n", lag * 0.01, best);
            check (std::abs (lag - 50) <= 4 && best > 0.6, "LFO des voyelles : période 0,5 s à 2 Hz", lag * 0.01);
        }
        // d) bruit : densité, vitesse, reproductibilité
        {
            const auto cN = noise (0.316);
            auto runNoise = [&] (double seed, double dens, double rate, double& frac, double& sw)
            {
                rnd::RandVocoder v; v.prepare (sr);
                auto p = mk (rnd::VocNoise, 16); p.noiseDensity = dens; p.noiseRate = rate; p.seed = seed; p.seedlock = true; v.update (p);
                v.reset();
                const auto& c = cN; const auto m = noise (0.0);
                std::vector<double> out (m.size());
                double open = 0, cnt = 0, switches = 0;
                std::vector<int> prev (16, -1);
                for (size_t i = 0; i < m.size(); ++i)
                {
                    double l, r; v.process (m[i], c[i], c[i], l, r); out[i] = l;
                    if (i % 16 == 0)
                        for (int b = 0; b < 16; ++b)
                        {
                            const int st = v.bandShape (b) > 0.0 ? 1 : 0;
                            open += st; cnt += 1;
                            if (prev[(size_t) b] >= 0 && st != prev[(size_t) b]) switches += 1;
                            prev[(size_t) b] = st;
                        }
                }
                frac = open / cnt;
                sw = switches / 16.0 / ((double) m.size() / sr);
                return out;
            };
            double f1, s1, f2, s2, f3, s3;
            const auto o1 = runNoise (7, 50, 4, f1, s1);
            const auto o2 = runNoise (7, 50, 4, f2, s2);
            const auto o3 = runNoise (8, 50, 4, f3, s3);
            double d12 = 0, d13 = 0;
            for (size_t i = 0; i < o1.size(); ++i) { d12 = std::max (d12, std::fabs (o1[i] - o2[i])); d13 = std::max (d13, std::fabs (o1[i] - o3[i])); }
            double f4, s4; runNoise (7, 20, 10, f4, s4);
            std::printf ("    bruit : densité 50 %% -> %.0f %% de bandes ouvertes, %.2f bascules/s/bande (attendu 2) ; densité 20 %%, 10 Hz -> %.0f %%, %.2f (attendu 3,2)\n", 100 * f1, s1, 100 * f4, s4);
            check (std::fabs (f1 - 0.5) < 0.1 && std::fabs (f4 - 0.2) < 0.08, "bruit : la densité règle la part de bandes ouvertes", f1);
            check (std::fabs (s1 - 2.0) < 0.7 && std::fabs (s4 - 3.2) < 1.0, "bruit : la vitesse règle le rythme des bascules", s1);
            check (d12 == 0.0 && d13 > 1e-3, "bruit : graine fixe reproductible, autre graine différente", d13);
        }
        // e) sans modulateur : la guitare se tait, les sources internes jouent au niveau de la porteuse
        for (int src : { rnd::VocGuitar, rnd::VocVowels, rnd::VocNoise })
        {
            rnd::RandVocoder v; v.prepare (sr);
            auto p = mk (src, 16); p.autoLevel = true; p.flatten = 50; v.update (p);
            std::vector<double> c, m;
            for (int k = 0; k < 3; ++k) { const auto a = noise (0.1); c.insert (c.end(), a.begin(), a.end()); }
            m.assign (c.size(), 0.0);
            const auto o = run (v, m, c, c);   // 12 s : le niveau auto est lissé sur 2 s
            const double lv = 20 * std::log10 (rms (o, (size_t) (sr * 8)) + 1e-12), lc = 20 * std::log10 (rms (c, 0));
            double pk = 0, pc = 0;
            for (size_t i = (size_t) (sr * 8); i < o.size(); ++i) { pk = std::max (pk, std::fabs (o[i])); pc = std::max (pc, std::fabs (c[i])); }
            char w[200]; std::snprintf (w, sizeof w, "modulateur muet, source %d : %s (RMS %.1f / porteuse %.1f dB, crête %.2f / %.2f)", src,
                                         src == 0 ? "silence" : "niveau auto : RMS de la porteuse ±2 dB sans dépasser sa crête", lv, lc, pk, pc);
            // tolérance 2,1 dB : MSVC mesure 2,006 dB là où GCC mesure moins de 2 (arrondis flottants différents)
            check (src == 0 ? lv < lc - 60 : (std::fabs (lv - lc) < 2.1 && pk < 1.2 * pc), w, lv - lc);
        }
        // f) formants par le LFO : même son que le potard une fois stabilisé, et balayage rapide sans saut
        {
            rnd::RandVocoder a, b; a.prepare (sr); b.prepare (sr);
            auto p = mk (rnd::VocVowels, 16); p.vowelDepth = 0; p.vowel = 0;
            auto pa = p; pa.formant = 7.0; a.update (pa);
            b.update (p); b.setFormantMod (7.0);
            const auto c = noise (0.316), m = noise (0.0);
            const auto oa = run (a, m, c, c), ob = run (b, m, c, c);
            double dif = 0, ref = 0;
            for (size_t i = (size_t) (sr * 1); i < oa.size(); ++i) { dif += (oa[i] - ob[i]) * (oa[i] - ob[i]); ref += oa[i] * oa[i]; }
            const double rel = 10 * std::log10 (dif / ref + 1e-30);
            std::printf ("    Formants +7 par le LFO vs le potard : écart %.0f dB\n", rel);
            check (rel < -80, "formants par le LFO : identique au potard en régime établi", rel);

            rnd::RandVocoder sw; sw.prepare (sr); sw.update (p);
            double peak = 0, peakFix = 0; bool finite = true;
            for (int i = 0; i < n; ++i)
            {
                sw.setFormantMod (12.0 * std::sin (2 * 3.141592653589793 * 8.0 * i / sr));
                double l, r; sw.process (0.0, c[(size_t) i], c[(size_t) i], l, r);
                finite = finite && std::isfinite (l);
                if (i > sr) peak = std::max (peak, std::fabs (l));
            }
            rnd::RandVocoder fx; fx.prepare (sr); fx.update (p);
            for (int i = 0; i < n; ++i) { double l, r; fx.process (0.0, c[(size_t) i], c[(size_t) i], l, r); if (i > sr) peakFix = std::max (peakFix, std::fabs (l)); }
            std::printf ("    Formants balayés ±12 demi-tons à 8 Hz : crête %.3f (fixe : %.3f)\n", peak, peakFix);
            check (finite && peak < 2.5 * peakFix, "formants balayés vite par le LFO : pas d'emballement", peak / peakFix);
        }
    }

    // 6) CPU : 32 bandes, stéréo
    {
        rnd::RandVocoder v;
        v.prepare (sr);
        rnd::VocoderParams p;
        p.enabled = true; p.bands = 32; p.sibilance = 20;
        v.update (p);
        const auto m = noise (0.1), cl = noise (0.3), cr = noise (0.3);
        double acc = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (int rep = 0; rep < 5; ++rep)
            for (int i = 0; i < n; ++i) { double l, r; v.process (m[(size_t) i], cl[(size_t) i], cr[(size_t) i], l, r); acc += l; }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("    CPU vocodeur 32 bandes stéréo : %.2f %% d'un coeur  [%g]\n", 100.0 * sec / 20.0, acc);
    }
    return failures == 0 ? 0 : 1;
}
