// Détecteur d'attaques (coup de médiator), partagé par le suivi de hauteur (RandSynth) et RandGuitar.
// Énergie au-dessus de 1 kHz (enveloppe rapide / moyenne lente) ou énergie large bande ; front montant avec
// hystérésis de réarmement et période réfractaire de 50 ms.
#pragma once

#include <cmath>

namespace rnd
{

class OnsetDetector
{
public:
    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        const double w = 2 * 3.141592653589793 * 1000.0 / sr, al = std::sin (w) / (2 * 0.7071), c = std::cos (w), a0 = 1 + al;
        b0 = (1 + c) * 0.5 / a0; b1 = -(1 + c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
        aFastUp = coef (0.0005); aFastDn = coef (0.010);
        aSlow = coef (0.050);
        aLvlUp = coef (0.002); aLvlDn = coef (0.050);
        reset();
    }

    void reset() noexcept
    {
        z1 = z2 = 0.0;
        hfFast = hfSlow = lvl = lvlSlow = 0.0;
        refractory = 0;
        armed = true;
    }

    // Seuil de montée de l'énergie aiguë (rapport enveloppe rapide / moyenne lente) : 2 par défaut (suivi de hauteur) ;
    // plus bas = plus sensible (attaques douces après une note forte), au risque d'attaques parasites.
    void setRatio (double hfRatio) noexcept { ratio = hfRatio < 1.2 ? 1.2 : hfRatio; }

    // Un échantillon ; `gate` en linéaire. Renvoie true sur une attaque.
    bool push (double x, double gate) noexcept
    {
        const double a = std::fabs (x);
        lvl = a > lvl ? aLvlUp * lvl + (1 - aLvlUp) * a : aLvlDn * lvl + (1 - aLvlDn) * a;
        lvlSlow = aSlow * lvlSlow + (1 - aSlow) * lvl;   // moyenne lente de la même enveloppe : rapport 1 en régime établi
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        const double h = std::fabs (y);
        hfFast = h > hfFast ? aFastUp * hfFast + (1 - aFastUp) * h : aFastDn * hfFast + (1 - aFastDn) * h;
        hfSlow = aSlow * hfSlow + (1 - aSlow) * hfFast;
        if (refractory > 0) --refractory;

        // attaque = front montant : se réarme seulement quand l'énergie est redescendue près de sa moyenne
        const bool rising = hfFast > ratio * hfSlow + 1e-9 || lvl > 1.6 * lvlSlow + 1e-9;
        if (! armed && hfFast < (1.0 + 0.25 * (ratio - 1.0)) * hfSlow + 1e-9 && lvl < 1.2 * lvlSlow + 1e-9)
            armed = true;
        const bool onset = armed && refractory == 0 && lvl > gate && rising;
        if (onset)
        {
            armed = false;
            refractory = (int) (0.050 * sr);
        }
        return onset;
    }

    double level() const noexcept { return lvl; }  // enveloppe de crête (montée 2 ms, descente 50 ms)

private:
    double coef (double sec) const noexcept { return std::exp (-1.0 / (sec * sr)); }

    double sr = 48000.0;
    double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double aFastUp = 0, aFastDn = 0, aSlow = 0, aLvlUp = 0, aLvlDn = 0;
    double hfFast = 0, hfSlow = 0, lvl = 0, lvlSlow = 0;
    int refractory = 0;
    bool armed = true;
    double ratio = 2.0;
};

} // namespace rnd
