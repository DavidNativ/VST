// RandSpark : étincelles sonores, glitch humanoïde. C++ pur (sans JUCE), sans allocation dans process().
//
// Quatre étages :
//   1. ÉTINCELLES : fragments très courts du passé de l'entrée (tampon de 4 s), joués à l'envers ou à l'endroit,
//      transposés, bégayés en rafale (chaque répétition un peu plus faible, parfois un demi-ton plus haut), parfois
//      écrasés (bits, fréquence). Déclenchement libre (Poisson + rafales), au tempo, ou sur les attaques de l'entrée.
//   2. CRIS : petites créatures synthétiques : source glottique (dent de scie à bande limitée + souffle) dans trois
//      formants qui glissent d'une voyelle à l'autre ; contour de hauteur tiré parmi montée, descente, arche,
//      trille, marches ; parfois une réponse rapide (dialogue).
//   3. VOIX : vocodeur (rnd::RandVocoder) dont la porteuse est le mélange étincelles + cris. Le modulateur est un
//      babil synthétique (syllabes : consonne, voyelle, silences, intonation), l'entrée, ou les sources internes du
//      vocodeur (voyelles, bruit). Le glitch prend la forme spectrale d'une parole : il « parle ».
//   4. MOUVEMENT : trois dérives aléatoires lissées (densité, hauteur, formants) : la part modulaire.
// Tout le hasard vient de générateurs Park-Miller semés par la graine : même graine, même suite d'événements.
#pragma once

#include "RandEngine.h"
#include "RandOnset.h"
#include "RandVocoder.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rnd
{
struct SparkParams
{
    // global
    double mix = 70.0;        // % de signal traité
    double outDb = 0.0;
    double width = 70.0;      // % largeur stéréo du traité
    double seed = 1.0;
    bool seedlock = true;
    int mode = 0;             // 0 libre, 1 tempo, 2 attaque
    int grid = 1;             // 0 = 1/32 ... 5 = 1 mesure
    double atkGateDb = -50.0;
    // étincelles
    bool sOn = true;
    double sRate = 4.0;       // Hz, en moyenne
    double sBurst = 40.0;     // % : taille des rafales
    double sLenLo = 8.0, sLenHi = 90.0;   // ms
    double sBack = 1.5;       // s : profondeur maximale dans le passé
    double sReverse = 70.0;   // % de fragments à l'envers
    double sPitchLo = -12.0, sPitchHi = 12.0;  // demi-tons
    bool sHarm = true;        // hauteurs harmoniques (octaves, quintes)
    int sStutter = 6;         // répétitions maximales
    double sCrush = 25.0;     // % de fragments écrasés
    double sDecay = 60.0;     // % : 0 = fragment plat, 100 = étincelle très percussive
    double sLevelDb = 0.0;
    // cris
    bool cOn = true;
    double cRate = 0.8;       // Hz
    double cLenLo = 60.0, cLenHi = 260.0;     // ms
    double cPitchLo = 400.0, cPitchHi = 1400.0;  // Hz
    double cRange = 9.0;      // demi-tons de contour
    double cWeights[5] = { 60, 50, 70, 40, 30 };  // montée, descente, arche, trille, marches
    double cRough = 25.0;     // % de souffle
    double cSize = 130.0;     // % : échelle des formants (> 100 = petite créature)
    double cLevelDb = -6.0;
    // voix
    bool vOn = true;
    int vSource = 0;          // 0 babil, 1 entrée, 2 voyelles, 3 bruit
    double vRate = 5.0;       // syllabes / s
    int vBands = 24;
    double vFormant = 0.0;    // demi-tons
    double vReleaseMs = 40.0;
    double vMix = 80.0;
    double vSib = 20.0;
    // mouvement
    double mDepth = 30.0;     // %
    double mSpeed = 0.3;      // Hz
};

struct SparkContext
{
    bool playing = false;
    double ppq = 0.0, bpm = 120.0;
};

// événements pour l'interface (fil audio → fil de messages, sans verrou)
struct SparkUiEvent
{
    double time = 0;       // s depuis le début du traitement
    int kind = 0;          // 0 étincelle à l'endroit, 1 à l'envers, 2 cri
    float pitch = 0;       // étincelle : demi-tons ; cri : Hz de départ
    float len = 0;         // s (étincelle : durée totale avec répétitions)
    float pan = 0;         // -1..1
    int contour = 0;       // cri : 0..4 ; étincelle : répétitions
    float range = 0;       // cri : demi-tons signés
};

class SparkUiFifo
{
public:
    static constexpr uint32_t kSize = 256;
    void push (const SparkUiEvent& e) noexcept
    {
        const uint32_t w = write.load (std::memory_order_relaxed);
        buf[w % kSize] = e;
        write.store (w + 1, std::memory_order_release);
    }
    // lit les événements depuis `last` (indice de l'appelant) ; renvoie le nombre copié
    int read (uint32_t& last, SparkUiEvent* dest, int maxN) const noexcept
    {
        const uint32_t w = write.load (std::memory_order_acquire);
        if (w - last > kSize) last = w - kSize;
        int n = 0;
        while (last != w && n < maxN)
            dest[n++] = buf[(last++) % kSize];
        return n;
    }

private:
    std::array<SparkUiEvent, kSize> buf {};
    std::atomic<uint32_t> write { 0 };
};

class RandSpark
{
public:
    static constexpr int kSparks = 16, kCries = 4;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        bufLen = (int) (4.5 * sr) + 1024;
        bufL.assign ((size_t) bufLen, 0.0f);
        bufR.assign ((size_t) bufLen, 0.0f);
        onset.prepare (sr);
        onset.setRatio (2.0);
        vocoder.prepare (sr);
        reset();
    }

    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        wpos = 0;
        filled = 0;
        for (auto& s : sparks) s.on = false;
        for (auto& c : cries) c = Cry {};
        babble = Babble {};
        onset.reset();
        vocoder.reset();
        dcL = dcR = dcxL = dcxR = 0;
        reseed();
    }

    // graine : relance tous les générateurs (même graine, même suite d'événements)
    void reseed()
    {
        const auto s = seedfrom (P.seed);
        rS = s; rC = (s * 31 + 7) % kM31 + 1; rB = (s * 53 + 11) % kM31 + 1; rM = (s * 97 + 13) % kM31 + 1;
        if (rC <= 0) rC = 1;
        if (rB <= 0) rB = 1;
        if (rM <= 0) rM = 1;
        nextSpark = 0.05 * sr;
        nextCry = 0.3 * sr;
        burstLeft = 0;
        for (auto& d : drift) d = Drift {};
        lastStep = -1;
        vocoder.reseed();
    }

    void setParams (const SparkParams& p)
    {
        const bool seedChanged = std::fabs (p.seed - P.seed) > 0.5;
        P = p;
        VocoderParams v;
        v.enabled = P.vOn;
        v.bands = P.vBands;
        v.fmin = 120.0; v.fmax = 9000.0; v.width = 1.0;
        v.attackMs = 2.0; v.releaseMs = P.vReleaseMs;
        v.formant = P.vFormant;
        v.flatten = 75.0;          // porteuse aplatie : le modulateur impose sa forme (effet « parole »)
        v.sibilance = P.vSib;
        v.mix = P.vMix;
        v.gainDb = 0.0;
        v.autoLevel = true;
        v.source = P.vSource == 2 ? VocVowels : P.vSource == 3 ? VocNoise : VocGuitar;
        v.vowel = 50.0; v.vowelRate = juce_max (0.05, P.vRate * 0.25); v.vowelDepth = 90.0; v.vowelShape = 2;
        v.noiseRate = P.vRate * 2.0; v.noiseDensity = 45.0;
        v.seed = P.seed; v.seedlock = P.seedlock;
        vocoder.update (v);
        if (seedChanged && P.seedlock) reseed();
    }

    void transportStarted() { if (P.seedlock) { reseed(); vocoder.reseed(); } }

    // un échantillon stéréo
    void process (double inL, double inR, double& outL, double& outR, const SparkContext& ctx) noexcept
    {
        // ---- tampon d'entrée
        bufL[(size_t) wpos] = (float) inL;
        bufR[(size_t) wpos] = (float) inR;
        wpos = (wpos + 1) % bufLen;
        if (filled < bufLen) ++filled;
        ++clock;

        // ---- mouvement : dérives lissées
        for (int i = 0; i < 3; ++i) stepDrift (drift[(size_t) i]);
        const double depth = P.mDepth * 0.01;
        const double rateMul = std::pow (2.0, depth * 2.0 * drift[0].value);
        const double pitchOff = depth * 7.0 * drift[1].value;
        const double formOff = depth * 6.0 * drift[2].value;
        vocoder.setFormantMod (formOff);

        // ---- déclenchement des étincelles
        const bool atk = onset.push (0.5 * (inL + inR), std::pow (10.0, P.atkGateDb / 20.0));
        if (P.sOn)
        {
            bool fire = false;
            if (P.mode == 0)
            {
                if (--nextSpark <= 0)
                {
                    fire = true;
                    const double rate = juce_max (0.05, P.sRate * rateMul);
                    nextSpark = juce_max (1.0, -std::log (juce_max (1e-9, lcg (rS))) / rate * sr);
                }
            }
            else if (P.mode == 1)
            {
                // tempo : à chaque pas de grille, probabilité = densité × durée du pas
                const double stepQ = std::pow (2.0, (double) P.grid - 3.0);  // en noires
                const double bpm = juce_max (20.0, ctx.bpm);
                const double ppq = ctx.playing ? ctx.ppq : (double) clock / sr * bpm / 60.0;
                const auto step = (int64_t) std::floor (ppq / stepQ + 1e-9);
                if (step != lastStep)
                {
                    if (lastStep >= 0)
                    {
                        const double stepSec = stepQ * 60.0 / bpm;
                        fire = lcg (rS) < juce_min (1.0, P.sRate * rateMul * stepSec);
                    }
                    lastStep = step;
                }
            }
            else if (atk)
                fire = lcg (rS) < 0.92;

            if (fire)
            {
                // rafale : 1 + jusqu'à 8 étincelles serrées
                const double u = lcg (rS);
                burstLeft = 1 + (int) std::floor (P.sBurst * 0.01 * 8.0 * u * u);
                burstGap = 0;
            }
            if (burstLeft > 0 && --burstGap <= 0)
            {
                startSpark (pitchOff);
                --burstLeft;
                burstGap = (int) ((0.008 + 0.05 * lcg (rS)) * sr);
            }
        }

        // ---- déclenchement des cris
        if (P.cOn && --nextCry <= 0)
        {
            const double rate = juce_max (0.02, P.cRate * juce_max (0.25, rateMul));
            nextCry = juce_max (1.0, -std::log (juce_max (1e-9, lcg (rC))) / rate * sr);
            startCry (formOff);
        }

        // ---- étincelles
        double sL = 0, sR = 0;
        for (auto& s : sparks)
            if (s.on) renderSpark (s, sL, sR);
        const double sg = std::pow (10.0, P.sLevelDb / 20.0);
        sL *= sg; sR *= sg;
        lastSparks = sL + sR;

        // ---- cris
        double cL = 0, cR = 0;
        for (auto& c : cries)
            if (c.on) renderCry (c, cL, cR);
        const double cg = std::pow (10.0, P.cLevelDb / 20.0);
        cL *= cg; cR *= cg;

        double wL = sL + cL, wR = sR + cR;

        // ---- voix humanoïde
        if (P.vOn)
        {
            double m = 0;
            if (P.vSource == 0) m = renderBabble();
            else if (P.vSource == 1) m = 0.5 * (inL + inR);
            vocoder.process (m, wL, wR, wL, wR);
        }

        // ---- largeur, mélange, sortie
        const double w = P.width * 0.01;
        const double mid = 0.5 * (wL + wR), side = 0.5 * (wL - wR) * w;
        wL = mid + side; wR = mid - side;
        const double mx = P.mix * 0.01;
        double oL = inL * (1.0 - mx) + wL * mx;
        double oR = inR * (1.0 - mx) + wR * mx;
        // anti-continu
        const double yL = oL - dcxL + 0.9995 * dcL; dcxL = oL; dcL = yL;
        const double yR = oR - dcxR + 0.9995 * dcR; dcxR = oR; dcR = yR;
        const double g = std::pow (10.0, P.outDb / 20.0);
        oL = yL * g; oR = yR * g;
        if (! std::isfinite (oL)) oL = 0;
        if (! std::isfinite (oR)) oR = 0;
        // saturation douce au-delà de -3 dBFS (les rafales peuvent s'empiler)
        outL = softClip (oL);
        outR = softClip (oR);
    }

    SparkUiFifo& uiEvents() noexcept { return fifo; }
    const SparkUiFifo& uiEvents() const noexcept { return fifo; }
    double timeSeconds() const noexcept { return (double) clock / sr; }
    int activeSparks() const noexcept { int n = 0; for (auto& s : sparks) n += s.on ? 1 : 0; return n; }
    int activeCries() const noexcept { int n = 0; for (auto& c : cries) n += c.on ? 1 : 0; return n; }
    double driftValue (int i) const noexcept { return drift[(size_t) i].value; }
    double sparksSum() const noexcept { return lastSparks; }   // somme des étincelles avant la voix (tests)

private:
    static double juce_max (double a, double b) noexcept { return a > b ? a : b; }
    static double juce_min (double a, double b) noexcept { return a < b ? a : b; }
    static double softClip (double x) noexcept
    {
        const double t = 0.7079;  // -3 dBFS
        const double a = std::fabs (x);
        if (a <= t) return x;
        const double y = t + (1.0 - t) * std::tanh ((a - t) / (1.0 - t));
        return x < 0 ? -y : y;
    }

    // ------------------------------------------------------------ mouvement
    struct Drift { double value = 0, from = 0, to = 0; int64_t pos = 0, len = 1; };
    void stepDrift (Drift& d) noexcept
    {
        if (++d.pos >= d.len)
        {
            d.from = d.to;
            d.to = lcg (rM) * 2.0 - 1.0;
            d.pos = 0;
            d.len = (int64_t) juce_max (16.0, sr / juce_max (0.01, P.mSpeed) * (0.5 + lcg (rM)));
        }
        const double t = (double) d.pos / (double) d.len;
        d.value = d.from + (d.to - d.from) * (0.5 - 0.5 * std::cos (kPi * t));
    }

    // ------------------------------------------------------------ étincelles
    struct Spark
    {
        bool on = false;
        double pos = 0, start = 0, inc = 1;    // lecture (indice absolu du tampon)
        int n = 0, len = 1, reps = 0;
        double gain = 1, gL = 1, gR = 1, tau = 1, stepRatio = 1;
        int hold = 1, holdCnt = 0;
        double holdL = 0, holdR = 0, q = 0;    // écrasement : maintien d'échantillon, quantification
    };

    double pickPitch (double pitchOff) noexcept
    {
        const double lo = juce_min (P.sPitchLo, P.sPitchHi), hi = juce_max (P.sPitchLo, P.sPitchHi);
        if (P.sHarm)
        {
            static const double h[] = { -24, -19, -12, -7, -5, 0, 5, 7, 12, 19, 24 };
            double cand[11];
            int n = 0;
            for (double v : h)
                if (v >= lo - 1e-9 && v <= hi + 1e-9) cand[n++] = v;
            if (n == 0) return juce_min (hi, juce_max (lo, 0.0)) + pitchOff;
            return cand[(int) std::floor (lcg (rS) * n) % n] + pitchOff;
        }
        return lo + (hi - lo) * lcg (rS) + pitchOff;
    }

    void startSpark (double pitchOff) noexcept
    {
        Spark* s = nullptr;
        for (auto& v : sparks)
            if (! v.on) { s = &v; break; }
        if (s == nullptr) return;   // toutes les voix occupées : l'étincelle est perdue (pas de vol, pas de clic)
        const double lo = juce_max (1.0, juce_min (P.sLenLo, P.sLenHi)), hi = juce_max (lo, juce_max (P.sLenLo, P.sLenHi));
        const double lenMs = lo * std::pow (hi / lo, lcg (rS));   // tirage logarithmique
        const bool rev = lcg (rS) * 100.0 < P.sReverse;
        const double st = pickPitch (pitchOff);
        const double ratio = std::pow (2.0, st / 12.0);
        const int len = juce_max (8.0, lenMs * 0.001 * sr) > 0 ? (int) juce_max (8.0, lenMs * 0.001 * sr) : 8;
        // profondeur : assez loin pour qu'une lecture à l'endroit et transposée ne rattrape pas l'écriture
        const double need = len * ratio + 64.0;
        const double maxBack = juce_min ((double) filled - 2.0, juce_max (need + 1.0, P.sBack * sr));
        if (maxBack <= need) return;   // pas encore assez de passé
        const double back = need + (maxBack - need) * lcg (rS);
        s->start = std::fmod ((double) wpos - back + 2.0 * bufLen, (double) bufLen);
        if (rev) s->start = std::fmod (s->start + len * ratio, (double) bufLen);   // à l'envers : départ à la fin du fragment
        s->pos = s->start;
        s->inc = rev ? -ratio : ratio;
        s->len = len;
        s->n = 0;
        const double ur = lcg (rS);
        s->reps = (int) std::floor (ur * ur * juce_max (0.0, (double) P.sStutter - 1.0) + 0.5);
        s->stepRatio = lcg (rS) < 0.35 ? std::pow (2.0, (lcg (rS) < 0.5 ? 1.0 : -1.0) / 12.0) : 1.0;
        s->gain = 0.6 + 0.4 * lcg (rS);
        const double pan = (lcg (rS) * 2.0 - 1.0);
        s->gL = std::sqrt (0.5 * (1.0 - pan));
        s->gR = std::sqrt (0.5 * (1.0 + pan));
        // éclat : constante de décroissance (en échantillons) ; 0 % = plat
        const double e = P.sDecay * 0.01;
        s->tau = e < 0.01 ? 1e9 : len * (0.08 + 0.9 * (1.0 - e) * (1.0 - e));
        if (lcg (rS) * 100.0 < P.sCrush)
        {
            s->hold = 2 + (int) std::floor (lcg (rS) * 10.0);
            s->q = std::pow (2.0, 3.0 + std::floor (lcg (rS) * 6.0));   // 3 à 8 bits
        }
        else
        {
            s->hold = 1;
            s->q = 0;
        }
        s->holdCnt = 0;
        s->on = true;
        SparkUiEvent ev;
        ev.time = (double) clock / sr; ev.kind = rev ? 1 : 0; ev.pitch = (float) st;
        ev.len = (float) (len * (1 + s->reps) / sr); ev.pan = (float) pan; ev.contour = s->reps;
        fifo.push (ev);
    }

    double readBuf (const std::vector<float>& b, double pos) const noexcept
    {
        const int i0 = (int) std::floor (pos);
        const double f = pos - i0;
        const int a = ((i0 % bufLen) + bufLen) % bufLen, c = (a + 1) % bufLen;
        return b[(size_t) a] + (b[(size_t) c] - b[(size_t) a]) * f;
    }

    void renderSpark (Spark& s, double& L, double& R) noexcept
    {
        double xl, xr;
        if (s.hold > 1)
        {
            if (s.holdCnt-- <= 0)
            {
                s.holdCnt = s.hold - 1;
                s.holdL = readBuf (bufL, s.pos);
                s.holdR = readBuf (bufR, s.pos);
                if (s.q > 0)
                {
                    s.holdL = std::round (s.holdL * s.q) / s.q;
                    s.holdR = std::round (s.holdR * s.q) / s.q;
                }
            }
            xl = s.holdL; xr = s.holdR;
        }
        else
        {
            xl = readBuf (bufL, s.pos);
            xr = readBuf (bufR, s.pos);
        }
        // enveloppe : attaque 0,4 ms, décroissance exponentielle, fondu de fin 2 ms
        const double n = (double) s.n;
        const double att = juce_min (1.0, n / juce_max (1.0, 0.0004 * sr));
        const double fadeLen = juce_max (1.0, juce_min (0.002 * sr, 0.3 * s.len));
        const double rel = juce_min (1.0, ((double) s.len - n) / fadeLen);
        const double env = att * rel * std::exp (-n / s.tau) * s.gain;
        L += xl * env * s.gL * 1.4142;
        R += xr * env * s.gR * 1.4142;
        s.pos += s.inc;
        if (++s.n >= s.len)
        {
            if (s.reps > 0)
            {
                // bégaiement : même fragment, un peu plus faible, parfois un demi-ton plus haut ou plus bas
                --s.reps;
                s.n = 0;
                s.pos = s.start;
                s.gain *= 0.74;
                s.inc *= s.stepRatio;
            }
            else
                s.on = false;
        }
    }

    // ------------------------------------------------------------ résonateur (passe-bande RBJ, crête 0 dB)
    struct Reso
    {
        double b0 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void set (double f, double q, double fs) noexcept
        {
            f = f < 40.0 ? 40.0 : (f > 0.45 * fs ? 0.45 * fs : f);
            const double w = kTwoPi * f / fs, al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            b0 = al / a0; b2 = -al / a0; a1 = -2.0 * std::cos (w) / a0; a2 = (1.0 - al) / a0;
        }
        double run (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = -a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };
    // formants (Hz) : A, E, I, O, U (voix d'homme, table Csound) ; multipliés par la taille
    static constexpr double kF[5][3] = { { 650, 1080, 2650 }, { 400, 1700, 2600 }, { 290, 1870, 2800 }, { 400, 800, 2600 }, { 350, 600, 2700 } };

    // dent de scie à bande limitée (polyBLEP)
    static double saw (double& ph, double dt) noexcept
    {
        ph += dt;
        if (ph >= 1.0) ph -= 1.0;
        return 2.0 * ph - 1.0 - blep (ph, dt);
    }

    // ------------------------------------------------------------ cris
    struct Cry
    {
        bool on = false;
        int n = 0, len = 1, contour = 0, steps = 4;
        double f0 = 500, range = 9, trill = 20, ph = 0, amp = 1, gL = 0.7, gR = 0.7, size = 1.3, rough = 0.25;
        int va = 0, vb = 1;
        Reso r[3];
        double noise = 0;
    };

    void startCry (double formOff) noexcept
    {
        Cry* c = nullptr;
        for (auto& v : cries)
            if (! v.on) { c = &v; break; }
        if (c == nullptr) return;
        *c = Cry {};
        const double lo = juce_max (5.0, juce_min (P.cLenLo, P.cLenHi)), hi = juce_max (lo, juce_max (P.cLenLo, P.cLenHi));
        c->len = (int) (lo * std::pow (hi / lo, lcg (rC)) * 0.001 * sr);
        const double flo = juce_max (50.0, juce_min (P.cPitchLo, P.cPitchHi)), fhi = juce_max (flo, juce_max (P.cPitchLo, P.cPitchHi));
        c->f0 = flo * std::pow (fhi / flo, lcg (rC));
        double tot = 0;
        for (double w : P.cWeights) tot += juce_max (0.0, w);
        double u = lcg (rC) * (tot > 0 ? tot : 1.0);
        c->contour = 2;
        if (tot > 0)
            for (int i = 0; i < 5; ++i)
            {
                const double w = juce_max (0.0, P.cWeights[i]);
                if (u < w) { c->contour = i; break; }
                u -= w;
            }
        c->range = P.cRange * (0.5 + 0.5 * lcg (rC));
        c->trill = 14.0 + 18.0 * lcg (rC);
        c->steps = 3 + (int) std::floor (lcg (rC) * 4.0);
        c->va = (int) std::floor (lcg (rC) * 5.0) % 5;
        c->vb = (int) std::floor (lcg (rC) * 5.0) % 5;
        c->amp = 0.55 + 0.45 * lcg (rC);
        const double pan = lcg (rC) * 1.6 - 0.8;
        c->gL = std::sqrt (0.5 * (1.0 - pan));
        c->gR = std::sqrt (0.5 * (1.0 + pan));
        c->size = P.cSize * 0.01 * std::pow (2.0, formOff / 12.0 * 0.5);
        c->rough = P.cRough * 0.01;
        c->on = true;
        // dialogue : une chance sur quatre qu'une autre créature réponde vite
        if (lcg (rC) < 0.25)
            nextCry = juce_min (nextCry, (double) c->len + (0.04 + 0.12 * lcg (rC)) * sr);
        SparkUiEvent ev;
        ev.time = (double) clock / sr; ev.kind = 2; ev.pitch = (float) c->f0; ev.len = (float) (c->len / sr);
        ev.pan = (float) pan; ev.contour = c->contour;
        ev.range = (float) (c->contour == 1 ? -c->range : c->range);
        fifo.push (ev);
    }

    void renderCry (Cry& c, double& L, double& R) noexcept
    {
        const double t = (double) c.n / (double) juce_max (1, c.len);
        double st = 0;
        switch (c.contour)
        {
            case 0: st = c.range * std::pow (t, 0.7); break;                                   // montée
            case 1: st = c.range * (1.0 - std::pow (t, 0.7)) - c.range; break;                 // descente
            case 2: st = c.range * std::sin (kPi * t); break;                                  // arche
            case 3: st = 0.3 * c.range * std::sin (kTwoPi * c.trill * (double) c.n / sr) + 0.15 * c.range * t; break;  // trille
            default: st = c.range * std::floor (t * c.steps) / juce_max (1, c.steps - 1); break;  // marches
        }
        const double f = c.f0 * std::pow (2.0, st / 12.0);
        // formants recalculés tous les 16 échantillons : glissement de la voyelle A vers la voyelle B
        if ((c.n & 15) == 0)
            for (int k = 0; k < 3; ++k)
            {
                const double fa = kF[c.va][k], fb = kF[c.vb][k];
                const double ff = (fa + (fb - fa) * t) * c.size;
                c.r[k].set (ff, k == 0 ? 6.0 : 9.0, sr);
            }
        const double src = saw (c.ph, f / sr) * (1.0 - c.rough) + (lcg (rC) * 2.0 - 1.0) * c.rough * 1.5;
        const double y = c.r[0].run (src) + 0.55 * c.r[1].run (src) + 0.3 * c.r[2].run (src);
        const double att = juce_min (1.0, c.n / juce_max (1.0, 0.004 * sr));
        const double relStart = 0.7;
        const double rel = t < relStart ? 1.0 : 0.5 + 0.5 * std::cos (kPi * (t - relStart) / (1.0 - relStart));
        const double shimmer = 1.0 + 0.15 * std::sin (kTwoPi * 7.3 * (double) c.n / sr + c.f0);
        const double v = y * att * rel * c.amp * shimmer * 1.6;
        L += v * c.gL;
        R += v * c.gR;
        if (++c.n >= c.len) c.on = false;
    }

    // ------------------------------------------------------------ babil (modulateur du vocodeur)
    struct Babble
    {
        int n = 0, len = 0, cons = 0, kind = 0;   // kind : 0 voyelle seule, 1 fricative, 2 plosive, 3 silence
        int va = 0, vb = 0;
        double f0 = 140, f0Target = 140, ph = 0, amp = 1;
        Reso r[3], hiss;
        int phrase = 0;
    };

    double renderBabble() noexcept
    {
        auto& b = babble;
        if (b.n >= b.len)
        {
            // nouvelle syllabe
            const double rate = juce_max (0.3, P.vRate);
            b.len = (int) (sr / rate * (0.6 + 0.8 * lcg (rB)));
            b.n = 0;
            b.va = b.vb;
            b.vb = (int) std::floor (lcg (rB) * 5.0) % 5;
            const double u = lcg (rB);
            b.kind = u < 0.12 ? 3 : u < 0.45 ? 1 : u < 0.7 ? 2 : 0;
            b.cons = (int) (b.len * (b.kind == 1 ? 0.3 : 0.12));
            if (--b.phrase <= 0)
            {
                b.phrase = 3 + (int) std::floor (lcg (rB) * 6.0);
                b.f0Target = 105.0 + 70.0 * lcg (rB);
            }
            b.amp = 0.6 + 0.4 * lcg (rB);
            b.hiss.set (4500.0 + 2500.0 * lcg (rB), 1.2, sr);
        }
        const double t = (double) b.n / (double) juce_max (1, b.len);
        if ((b.n & 15) == 0)
            for (int k = 0; k < 3; ++k)
            {
                const double fa = kF[b.va][k], fb = kF[b.vb][k];
                const double g = juce_min (1.0, t * 3.0);   // la voyelle s'installe au premier tiers
                b.r[k].set (fa + (fb - fa) * g, k == 0 ? 5.0 : 8.0, sr);
            }
        b.f0 += (b.f0Target * (1.0 - 0.12 * t) - b.f0) * 0.0005;   // intonation qui retombe en fin de syllabe
        double v = 0;
        if (b.kind != 3)
        {
            const double src = saw (b.ph, b.f0 / sr);
            const double vow = b.r[0].run (src) + 0.6 * b.r[1].run (src) + 0.3 * b.r[2].run (src);
            const double on = b.n < b.cons ? 0.0 : juce_min (1.0, (b.n - b.cons) / (0.01 * sr));
            const double off = t > 0.8 ? juce_max (0.0, (1.0 - t) / 0.2) : 1.0;
            v = vow * on * off;
            if (b.n < b.cons)
            {
                const double nz = lcg (rB) * 2.0 - 1.0;
                if (b.kind == 1) v += b.hiss.run (nz) * 0.8;                                  // fricative
                else if (b.kind == 2 && b.n < (int) (0.006 * sr)) v += nz * 0.9;             // plosive
            }
        }
        ++b.n;
        return v * b.amp * 0.45;   // niveau calé : le vocodeur suit le niveau du modulateur
    }

    // ------------------------------------------------------------ état
    double sr = 48000.0;
    SparkParams P;
    std::vector<float> bufL, bufR;
    int bufLen = 1, wpos = 0, filled = 0;
    int64_t clock = 0;
    int64_t rS = 1, rC = 1, rB = 1, rM = 1;
    double nextSpark = 0, nextCry = 0;
    int burstLeft = 0, burstGap = 0;
    int64_t lastStep = -1;
    std::array<Spark, kSparks> sparks {};
    std::array<Cry, kCries> cries {};
    std::array<Drift, 3> drift {};
    Babble babble;
    OnsetDetector onset;
    RandVocoder vocoder;
    SparkUiFifo fifo;
    double dcL = 0, dcR = 0, dcxL = 0, dcxR = 0;
    double lastSparks = 0;
};
} // namespace rnd
