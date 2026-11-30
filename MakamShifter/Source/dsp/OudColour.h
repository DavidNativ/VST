#pragma once
// Couleur « oud » (section 3.7) : optionnelle, désactivable, après le shifter. N'améliore pas la latence.
//
//  - Double chœur : le oud a des cordes doublées. La 2e voix est produite par le moteur (une paire de têtes de
//    plus dans chaque slot du shifter, voir MakamEngine) : même décalage microtonal × courseDetune (+5 c par
//    défaut), retardée de courseDelayMs (1,2 ms). Elle est lue dans le tampon d'entrée, qui a L échantillons
//    d'avance sur la sortie : c'est ce qui permet un retard de 1,2 ms seulement malgré la fenêtre du shifter.
//    Les deux voix sont mélangées à niveau égal (somme × 0,707).
//  - Caisse : cloche +3 dB vers 250 Hz (Q 1), creux −4 dB vers 3,5 kHz (Q 1), passe-haut 70 Hz (12 dB/oct).
//  - Sustain court : au-delà d'un temps de tenue (200 / 400 / 800 ms pour court / moyen / long), une
//    décroissance supplémentaire de 40 / 20 / 10 dB/s s'ajoute à celle de la corde. Au maximum du réglage,
//    rien n'est ajouté. Remise à zéro (en 3 ms) à chaque attaque.
//  - oudMix : 0 = son du shifter seul, 1 = son coloré seul. Activation / désactivation en fondu de 10 ms.
// Pas de réverbération : elle se met dans le DAW.
#include <cmath>
#include <array>
#include <algorithm>

namespace makam {

struct OudParams
{
    bool enabled = false;
    float mix = 1.f;
    float courseDetuneCents = 5.f;
    float courseDelayMs = 1.2f;
    float sustain = 0.5f;          // 0 = court, 0,5 = moyen, 1 = long (rien ajouté)
};

class OudColour
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        designPeak (eq[0], 250.0, 1.0, 3.0);
        designPeak (eq[1], 3500.0, 1.0, -4.0);
        designHighpass (eq[2], 70.0, 0.7071);
        reset();
    }

    void reset()
    {
        for (auto& b : eq) b.z1 = b.z2 = 0.f;
        onAmount = p.enabled ? 1.f : 0.f;
        sinceOnset = 1 << 30; susGain = 1.f;
    }

    void setParams (const OudParams& np) noexcept { p = np; }
    const OudParams& params() const noexcept { return p; }
    bool active() const noexcept { return p.enabled || onAmount > 0.f; }
    double courseRatio() const noexcept { return std::pow (2.0, p.courseDetuneCents / 1200.0); }
    int courseDelaySamples() const noexcept { return (int) std::lround (std::clamp (p.courseDelayMs, 0.5f, 2.f) * 0.001 * fs); }

    void noteOnset() noexcept { sinceOnset = 0; }

    inline float process (float main, float course) noexcept
    {
        const float target = p.enabled ? 1.f : 0.f;
        const float step = 1.f / (float) (0.010 * fs);
        if (onAmount < target) onAmount = std::min (target, onAmount + step);
        else if (onAmount > target) onAmount = std::max (target, onAmount - step);
        if (onAmount <= 0.f) return main;

        float x = (main + course) * 0.70710678f;
        for (auto& b : eq) x = b.tick (x);

        // sustain court
        const double s = std::clamp ((double) p.sustain, 0.0, 1.0);
        float g = 1.f;
        if (s < 0.98)
        {
            const double holdS = 0.2 * std::pow (4.0, s);
            const double rateDbPerS = 40.0 * std::pow (0.25, s);
            const double t = (double) sinceOnset / fs;
            const double extraDb = t > holdS ? -rateDbPerS * (t - holdS) : 0.0;
            g = (float) std::pow (10.0, std::max (-120.0, extraDb) / 20.0);
        }
        if (sinceOnset < (1 << 30)) ++sinceOnset;
        // remise à 1 en 3 ms à l'attaque, descente libre sinon
        if (g > susGain) susGain = std::min (g, susGain + 1.f / (float) (0.003 * fs));
        else susGain = g;
        x *= susGain;

        const float wetAmt = onAmount * std::clamp (p.mix, 0.f, 1.f);
        return (1.f - wetAmt) * main + wetAmt * x;
    }

private:
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        inline float tick (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    void designPeak (Biquad& b, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w0 = 2.0 * 3.14159265358979323846 * f / fs;
        const double alpha = std::sin (w0) / (2.0 * q), c = std::cos (w0), a0 = 1.0 + alpha / A;
        b.b0 = (float) ((1.0 + alpha * A) / a0); b.b1 = (float) (-2.0 * c / a0); b.b2 = (float) ((1.0 - alpha * A) / a0);
        b.a1 = (float) (-2.0 * c / a0); b.a2 = (float) ((1.0 - alpha / A) / a0);
    }

    void designHighpass (Biquad& b, double f, double q)
    {
        const double w0 = 2.0 * 3.14159265358979323846 * f / fs, c = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * q), a0 = 1.0 + alpha;
        b.b0 = (float) ((1 + c) / 2 / a0); b.b1 = (float) (-(1 + c) / a0); b.b2 = b.b0;
        b.a1 = (float) (-2 * c / a0); b.a2 = (float) ((1 - alpha) / a0);
    }

    double fs = 48000.0;
    OudParams p;
    std::array<Biquad, 3> eq;
    float onAmount = 0.f, susGain = 1.f;
    int sinceOnset = 1 << 30;
};

} // namespace makam
