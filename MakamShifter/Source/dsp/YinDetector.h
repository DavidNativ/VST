#pragma once
// Détecteur de hauteur YIN (de Cheveigné & Kawahara, 2002), monophonique.
// Header-only, sans dépendance, sans allocation dans analyze().
//
// v0.2 : la fenêtre d'intégration et la plage de retards sont choisies à chaque appel (dans les limites fixées
// par prepare). Pendant une note, le suivi n'a pas besoin d'un cadre dimensionné pour le Mi grave : on le
// réduit autour de la période courante (voir MakamEngine::trackerFrame).
#include <vector>
#include <cmath>
#include <algorithm>

namespace makam {

class YinDetector
{
public:
    struct Result { float hz = 0.f; float aperiodicity = 1.f; bool voiced = false; };

    // minHz / maxHz : bornes absolues (dimensionnent les tableaux)
    void prepare (double sampleRate, float minHz, float maxHz, float threshold = 0.15f)
    {
        fs = sampleRate;
        thresh = threshold;
        tauMinAbs = std::max (2, (int) std::floor (fs / maxHz));
        tauMaxAbs = (int) std::ceil (fs / minHz) + 2;
        diff.assign ((size_t) tauMaxAbs + 3, 0.f);
        cmnd.assign ((size_t) tauMaxAbs + 3, 1.f);
    }

    int maxTau() const noexcept { return tauMaxAbs; }
    int minTau() const noexcept { return tauMinAbs; }
    double sampleRate() const noexcept { return fs; }

    // frame : au moins window + tauMax + 1 échantillons (les plus récents à la fin, frame[0] = le plus ancien)
    Result analyze (const float* frame, int window, int tauMin, int tauMax) noexcept
    {
        Result r;
        tauMax = std::min (tauMax, tauMaxAbs);
        tauMin = std::max (tauMin, 2);
        if (tauMax <= tauMin + 2 || window < 8) return r;
        const int W = window;

        // 1) fonction de différence (on la calcule depuis 1 : la normalisation cumulée en a besoin)
        for (int tau = 1; tau <= tauMax + 1; ++tau)
        {
            const float* a = frame;
            const float* b = frame + tau;
            float s = 0.f;
            for (int j = 0; j < W; ++j) { const float d = a[j] - b[j]; s += d * d; }
            diff[(size_t) tau] = s;
        }
        // 2) différence normalisée cumulée (CMNDF)
        cmnd[0] = 1.f;
        float running = 0.f;
        for (int tau = 1; tau <= tauMax + 1; ++tau)
        {
            running += diff[(size_t) tau];
            cmnd[(size_t) tau] = running > 0.f ? diff[(size_t) tau] * (float) tau / running : 1.f;
        }
        // 3) premier minimum sous le seuil
        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (cmnd[(size_t) tau] < thresh)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0)
        {
            best = tauMin;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (cmnd[(size_t) tau] < cmnd[(size_t) best]) best = tau;
        }
        r.aperiodicity = cmnd[(size_t) best];
        r.voiced = r.aperiodicity < 0.30f;

        // 4) interpolation parabolique
        float tauF = (float) best;
        if (best > 1 && best <= tauMax)
        {
            const float s0 = cmnd[(size_t) best - 1], s1 = cmnd[(size_t) best], s2 = cmnd[(size_t) best + 1];
            const float den = s0 - 2.f * s1 + s2;
            if (std::abs (den) > 1e-12f) tauF += 0.5f * (s0 - s2) / den;
        }
        r.hz = (float) (fs / tauF);
        return r;
    }

private:
    double fs = 24000.0;
    float thresh = 0.15f;
    int tauMinAbs = 2, tauMaxAbs = 700;
    std::vector<float> diff, cmnd;
};

} // namespace makam
