#pragma once
// Attaque douce déclenchée à chaque note (son « oud », section 3.4).
// Elle masque la phase où la note n'est pas encore reconnue : à ce moment la sortie est basse et sombre.
//
//  - Enveloppe de volume : de attackDepth (défaut −18 dB) à 0 dB en attackMs (défaut 20 ms), linéaire en dB
//    (courbe exponentielle en amplitude). Une pré-rampe de 1 ms descend vers attackDepth juste avant t0 :
//    sans elle, la fin de la note précédente serait coupée net de 18 dB (clic grave).
//  - Passe-bas 12 dB/oct (SVF, Q 0,8 : résonance douce) qui s'ouvre en même temps de attackToneStart à 8 kHz,
//    puis jusqu'à l'ouverture complète (0,45·fs) en 2 × attackMs, après quoi le filtre est retiré par un fondu
//    de 5 ms : en dehors des attaques le son n'est pas filtré. La fréquence est lissée à chaque échantillon
//    (constante de 0,3 ms sur le logarithme de la fréquence) : pas d'effet d'escalier.
//  - Option « attendre la décision » : tant que la note n'est pas reconnue, le gain ne dépasse pas −6 dB,
//    avec un plafond de 30 ms après t0 pour ne jamais avaler une note. Quand la décision est appliquée,
//    le plafond remonte à 0 dB en 3 ms.
//  - attackMs = 0 : rien (attaque normale), y compris pour l'attente de décision.
#include <cmath>
#include <algorithm>

namespace makam {

class SoftAttack
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        fMax = 0.45 * fs;
        logF = std::log (fMax);
        smooth = 1.0 - std::exp (-1.0 / (0.0003 * fs));
        reset();
    }

    void reset()
    {
        state = Idle; gainDb = 0.f; capDb = 0.f; holding = false; wet = 0.f;
        ic1 = ic2 = 0.f; logF = std::log (fMax);
    }

    void setParams (float attackMs_, float depthDb_, float toneStartHz_, bool hold_) noexcept
    {
        attackMs = std::max (0.f, attackMs_); depthDb = std::min (0.f, depthDb_);
        toneStart = std::max (100.f, toneStartHz_); holdEnabled = hold_;
    }

    bool enabled() const noexcept { return attackMs > 0.05f; }

    // Déclenche la pré-rampe ; t0 tombe preSamples plus tard.
    void trigger (int preSamples) noexcept
    {
        if (! enabled()) return;
        state = Pre;
        pos = 0; preLen = std::max (1, preSamples);
        preFromDb = currentDb(); preFromWet = wet;
        riseLen = std::max (1, (int) std::lround (attackMs * 0.001 * fs));
        openLen = 2 * riseLen;
        holding = holdEnabled;
        holdLeft = preLen + (int) std::lround (0.030 * fs);
    }

    void releaseHold() noexcept { holding = false; }
    bool isHolding() const noexcept { return holding; }
    float currentGainDb() const noexcept { return std::min (gainDb, capDb); }

    inline float process (float x) noexcept
    {
        double targetLogF = std::log (fMax);
        switch (state)
        {
            case Idle: gainDb = 0.f; break;
            case Pre:
            {
                const float p = (float) (pos + 1) / (float) preLen;
                gainDb = preFromDb + (depthDb - preFromDb) * p;
                wet = preFromWet + (1.f - preFromWet) * p;
                targetLogF = std::log ((double) toneStart);
                if (++pos >= preLen) { state = Rise; pos = 0; }
                break;
            }
            case Rise:
            {
                const double p = (double) pos / riseLen;
                gainDb = depthDb * (float) (1.0 - p);
                wet = 1.f;
                targetLogF = std::log ((double) toneStart) + p * (std::log (8000.0) - std::log ((double) toneStart));
                if (++pos >= riseLen) { state = Open; pos = 0; }
                break;
            }
            case Open:
            {
                const double p = (double) pos / openLen;
                gainDb = 0.f;
                targetLogF = std::log (8000.0) + p * (std::log (fMax) - std::log (8000.0));
                if (++pos >= openLen) { state = Neutral; pos = 0; }
                break;
            }
            case Neutral:
            {
                gainDb = 0.f;
                wet = std::max (0.f, wet - 1.f / (float) (0.005 * fs));
                if (wet <= 0.f) state = Idle;
                break;
            }
        }
        // plafond « attendre la décision »
        if (holding)
        {
            capDb = std::max (-6.f, capDb - 6.f / (float) (0.001 * fs));
            if (--holdLeft <= 0) holding = false;
        }
        else if (capDb < 0.f) capDb = std::min (0.f, capDb + 6.f / (float) (0.003 * fs));

        // filtre : fréquence lissée (log), SVF trapézoïdal (Simper)
        logF += (targetLogF - logF) * smooth;
        const double g = std::tan (kPiLocal * std::min (std::exp (logF), 0.49 * fs) / fs);
        const double a1 = 1.0 / (1.0 + g * (g + kDamp)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = (float) (a1 * ic1 + a2 * v3);
        const float v2 = (float) (ic2 + a2 * ic1 + a3 * v3);
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        const float filtered = wet > 0.f ? wet * v2 + (1.f - wet) * x : x;

        const float db = std::min (gainDb, capDb);
        return db < -0.001f ? filtered * std::pow (10.f, db / 20.f) : filtered;
    }

private:
    enum State { Idle, Pre, Rise, Open, Neutral };
    static constexpr double kPiLocal = 3.14159265358979323846;
    static constexpr double kDamp = 1.0 / 0.8;   // Q 0,8

    float currentDb() const noexcept { return std::min (gainDb, capDb); }

    double fs = 48000.0, fMax = 21600.0, logF = 10.0, smooth = 0.07;
    float attackMs = 20.f, depthDb = -18.f, toneStart = 1500.f;
    bool holdEnabled = true, holding = false;
    State state = Idle;
    int pos = 0, preLen = 48, riseLen = 960, openLen = 1920, holdLeft = 0;
    float gainDb = 0.f, capDb = 0.f, preFromDb = 0.f, preFromWet = 0.f, wet = 0.f;
    float ic1 = 0.f, ic2 = 0.f;
};

} // namespace makam
