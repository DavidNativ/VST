// RandTaraf : cordes sympathiques pour guitare (les taraf du sitar). C++ pur, sans JUCE, sans allocation dans process().
//
// Une banque de 6 à 16 cordes (guides d'onde de Karplus-Strong), accordées sur une gamme et une tonique, est excitée
// par l'entrée : chaque corde ne s'éveille que si la guitare joue près de sa fréquence (ou d'un harmonique), comme les
// cordes sympathiques d'un sitar ou d'une viole d'amour. Autour :
//   CHŒUR  : chaque corde est doublée, désaccordée de quelques cents (battements, couleur d'oud / de 12 cordes) ;
//   JAWARI : grésillement du chevalet du sitar (non-linéarité douce, seulement sur ce qui résonne) ;
//   DÉRIVE : chaque corde dérive lentement autour de sa hauteur (hasard lissé) : l'accord respire ;
//   PLUIE  : de temps en temps, une corde est effleurée seule (hasard) : un halo même quand on ne joue pas.
// Le son direct passe sans latence ; tout le hasard vient d'un générateur semé par la graine.
#pragma once

#include "RandEngine.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rnd
{
struct TarafParams
{
    int strings = 12;          // 6..16
    int scale = 0;             // 0 andaluz, 1 frigio, 2 mayor, 3 menor, 4 pentatónica, 5 acorde (1-3-5)
    int root = 4;              // 0 = do ... 4 = mi
    int reg = 1;               // registre : 0 grave, 1 medio, 2 agudo
    double sympathy = 50.0;    // % : sensibilité des cordes à l'entrée
    double sustain = 6.0;      // s : T60 des cordes
    double bright = 60.0;      // %
    double chorus = 6.0;       // cents
    double jawari = 15.0;      // %
    double drift = 30.0;       // % : ±12 cents au maximum
    double driftSpeed = 0.2;   // Hz
    double rain = 0.5;         // cordes effleurées par seconde
    double rainLevelDb = -12.0;
    double mix = 40.0;         // % de résonance ajoutée
    double width = 80.0;       // %
    double outDb = 0.0;
    double seed = 1.0;
    bool seedlock = true;
};

class RandTaraf
{
public:
    static constexpr int kMax = 16;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int maxLen = (int) (sr / 40.0) + 8;   // corde la plus grave : 40 Hz
        for (auto& s : str)
            for (auto& w : s.wg)
                w.line.assign ((size_t) maxLen, 0.0f);
        // filtre d'entrée : passe-haut 90 Hz (micro dans la caisse) et passe-bas 6 kHz
        setHP (inHP, 90.0);
        setLP (inLP, 6000.0);
        reset();
    }

    void reset()
    {
        for (auto& s : str)
        {
            for (auto& w : s.wg) { std::fill (w.line.begin(), w.line.end(), 0.0f); w.pos = 0; w.lp = 0; }
            s.env = 0; s.drift = 0; s.dFrom = 0; s.dTo = 0; s.dPos = 0; s.dLen = 1;
        }
        inHP.z1 = inHP.z2 = inLP.z1 = inLP.z2 = 0;
        reseed();
        tune();
    }

    void reseed() { r = seedfrom (P.seed); nextRain = (int64_t) (0.5 * sr); }

    void setParams (const TarafParams& p)
    {
        const bool seedChanged = std::fabs (p.seed - P.seed) > 0.5;
        P = p;
        if (seedChanged && P.seedlock) reseed();
        tune();   // peu coûteux (16 cordes) : accordage, pertes et panoramiques suivent les réglages
        // perte par période pour un T60 donné ; brillance = filtre passe-bas d'un pôle dans la boucle
        lpCoef = 0.05 + 0.9 * (1.0 - P.bright * 0.01) * (1.0 - P.bright * 0.01);
    }

    void transportStarted() { if (P.seedlock) reseed(); }

    void process (double inL, double inR, double& outL, double& outR) noexcept
    {
        const double x = run (inLP, run (inHP, 0.5 * (inL + inR)));
        const double exc = x * 0.02 * P.sympathy * 0.01;

        // pluie : une corde effleurée de temps en temps
        if (P.rain > 0.001 && --nextRain <= 0)
        {
            nextRain = (int64_t) mx (1.0, -std::log (mx (1e-9, lcg (r))) / P.rain * sr);
            const int k = (int) std::floor (lcg (r) * nStr) % mx (1, nStr);
            pluck (k, std::pow (10.0, P.rainLevelDb / 20.0) * (0.4 + 0.6 * lcg (r)));
        }

        double L = 0, R = 0;
        const double depth = P.drift * 0.01 * 12.0;   // cents
        const bool upd = (ctl++ & 31) == 0;          // hauteurs (dérive, chœur) recalculées tous les 32 échantillons
        for (int k = 0; k < nStr; ++k)
        {
            auto& s = str[(size_t) k];
            stepDrift (s);
            double y = 0;
            for (int c = 0; c < 2; ++c)
            {
                auto& w = s.wg[(size_t) c];
                if (upd)
                {
                    const double cents = s.drift * depth + (c == 0 ? -0.5 : 0.5) * P.chorus;
                    w.len = s.baseLen * std::pow (2.0, -cents / 1200.0);
                }
                const double len = w.len;
                // lecture fractionnaire (interpolation linéaire), filtre de perte, réinjection
                const double rp = (double) w.pos - len;
                const int i0 = (int) std::floor (rp);
                const double f = rp - i0;
                const int n = (int) w.line.size();
                const int a = ((i0 % n) + n) % n, b = (a + 1) % n;
                double d = w.line[(size_t) a] + (w.line[(size_t) b] - w.line[(size_t) a]) * f;
                w.lp = w.lp + (1.0 - lpCoef) * (d - w.lp);
                double v = w.lp * s.loss + exc + w.inject;
                w.inject = 0;
                if (! std::isfinite (v)) v = 0;
                w.line[(size_t) w.pos] = (float) v;
                w.pos = (w.pos + 1) % n;
                y += d;
            }
            y *= 0.5;
            // jawari : la corde « frise » d'autant plus qu'elle vibre fort (non-linéarité hors de la boucle)
            if (P.jawari > 0.01)
            {
                const double j = P.jawari * 0.01;
                y += j * (std::tanh (6.0 * y) / 6.0 - y) * 2.0 + j * 0.8 * (y * std::fabs (y)) * 4.0;
            }
            s.env = mx (std::fabs (y), s.env * 0.9995);
            L += y * s.gL;
            R += y * s.gR;
        }
        const double mixv = P.mix * 0.01 * 2.0;
        const double g = std::pow (10.0, P.outDb / 20.0);
        outL = softClip ((inL + L * mixv) * g);
        outR = softClip ((inR + R * mixv) * g);
        lastWet = L + R;
    }

    // ---- interface / tests
    int numStrings() const noexcept { return nStr; }
    double stringFreq (int k) const noexcept { return str[(size_t) k].freq; }
    double stringMidi (int k) const noexcept { return str[(size_t) k].midi; }
    double stringLevel (int k) const noexcept { return str[(size_t) k].env; }
    double wetSum() const noexcept { return lastWet; }

private:
    struct Biq { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0; };
    void setHP (Biq& f, double fc)
    {
        const double w = kTwoPi * fc / sr, al = std::sin (w) / (2 * 0.7071), c = std::cos (w), a0 = 1 + al;
        f.b0 = (1 + c) * 0.5 / a0; f.b1 = -(1 + c) / a0; f.b2 = f.b0; f.a1 = -2 * c / a0; f.a2 = (1 - al) / a0;
    }
    void setLP (Biq& f, double fc)
    {
        const double w = kTwoPi * fc / sr, al = std::sin (w) / (2 * 0.7071), c = std::cos (w), a0 = 1 + al;
        f.b0 = (1 - c) * 0.5 / a0; f.b1 = (1 - c) / a0; f.b2 = f.b0; f.a1 = -2 * c / a0; f.a2 = (1 - al) / a0;
    }
    static double run (Biq& f, double x) noexcept
    {
        const double y = f.b0 * x + f.z1;
        f.z1 = f.b1 * x - f.a1 * y + f.z2;
        f.z2 = f.b2 * x - f.a2 * y;
        return y;
    }
    static double mx (double a, double b) noexcept { return a > b ? a : b; }
    static int mx (int a, int b) noexcept { return a > b ? a : b; }
    static double softClip (double x) noexcept
    {
        const double t = 0.7079, a = std::fabs (x);
        if (a <= t) return std::isfinite (x) ? x : 0.0;
        const double y = t + (1.0 - t) * std::tanh ((a - t) / (1.0 - t));
        return x < 0 ? -y : y;
    }

    struct Waveguide
    {
        std::vector<float> line;
        int pos = 0;
        double lp = 0, inject = 0, len = 100;
    };
    struct Str
    {
        std::array<Waveguide, 2> wg;
        double freq = 110, midi = 45, baseLen = 100, loss = 0.999, gL = 0.7, gR = 0.7, env = 0;
        double drift = 0, dFrom = 0, dTo = 0;
        int64_t dPos = 0, dLen = 1;
    };

    static const int* scaleDegrees (int s, int& n) noexcept
    {
        static const int sc[6][7] = { { 0, 1, 4, 5, 7, 8, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 5, 7, 9, 11 },
                                      { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 4, 7, 9, 0, 0 }, { 0, 4, 7, 0, 0, 0, 0 } };
        static const int cnt[6] = { 7, 7, 7, 7, 5, 3 };
        const int i = s < 0 ? 0 : (s > 5 ? 5 : s);
        n = cnt[i];
        return sc[i];
    }

    // accordage : degrés de la gamme en montant à partir de la tonique dans le registre choisi
    void tune()
    {
        nStr = P.strings < 6 ? 6 : (P.strings > kMax ? kMax : P.strings);
        int n = 7;
        const int* deg = scaleDegrees (P.scale, n);
        const int base = (P.reg == 0 ? 36 : P.reg == 1 ? 48 : 60) + P.root;   // mi : 40 / 52 / 64
        for (int k = 0; k < nStr; ++k)
        {
            auto& s = str[(size_t) k];
            s.midi = base + 12 * (k / n) + deg[k % n];
            s.freq = 440.0 * std::pow (2.0, (s.midi - 69.0) / 12.0);
            s.baseLen = sr / s.freq;
            for (auto& w : s.wg) w.len = s.baseLen;
            ctl = 0;
            // perte par passage pour un T60 de sustain secondes
            s.loss = std::pow (10.0, -3.0 / (mx (0.2, P.sustain) * s.freq));
            // panoramique : les cordes s'ouvrent en éventail de la grave (centre gauche) à l'aiguë (droite)
            const double pan = (k % 2 ? 1.0 : -1.0) * (0.2 + 0.8 * (double) k / (double) mx (1, nStr - 1)) * P.width * 0.01;
            s.gL = std::sqrt (0.5 * (1.0 - pan));
            s.gR = std::sqrt (0.5 * (1.0 + pan));
        }
    }

    void pluck (int k, double amp) noexcept
    {
        auto& s = str[(size_t) k];
        // impulsion de bruit courte injectée au fil des échantillons (une demi-période)
        for (auto& w : s.wg)
        {
            const int n = (int) w.line.size();
            const int len = (int) s.baseLen;
            for (int i = 0; i < len && i < n; ++i)
            {
                const int idx = ((w.pos - 1 - i) % n + n) % n;
                w.line[(size_t) idx] += (float) ((lcg (r) * 2.0 - 1.0) * amp * (1.0 - (double) i / len));
            }
        }
    }

    void stepDrift (Str& s) noexcept
    {
        if (++s.dPos >= s.dLen)
        {
            s.dFrom = s.dTo;
            s.dTo = lcg (r) * 2.0 - 1.0;
            s.dPos = 0;
            s.dLen = (int64_t) mx (16.0, sr / mx (0.01, P.driftSpeed) * (0.5 + lcg (r)));
        }
        const double t = (double) s.dPos / (double) s.dLen;
        s.drift = s.dFrom + (s.dTo - s.dFrom) * (0.5 - 0.5 * std::cos (kPi * t));
    }

    double sr = 48000.0;
    TarafParams P;
    std::array<Str, kMax> str {};
    int nStr = 12;
    double lpCoef = 0.2;
    Biq inHP, inLP;
    int64_t r = 1;
    int64_t nextRain = 0;
    double lastWet = 0;
    uint32_t ctl = 0;
};
} // namespace rnd
