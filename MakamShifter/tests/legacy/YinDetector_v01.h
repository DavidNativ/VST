#pragma once
// Détecteur de hauteur YIN (de Cheveigné & Kawahara, 2002), monophonique.
// Header-only, sans dépendance, sans allocation dans analyze().
#include <vector>
#include <cmath>
#include <algorithm>

namespace makam_v01 {

class YinDetector
{
public:
    struct Result { float hz = 0.f; float aperiodicity = 1.f; bool voiced = false; };

    void prepare (double sampleRate, float minHz = 70.f, float maxHz = 1400.f, float threshold = 0.15f)
    {
        fs = sampleRate;
        thresh = threshold;
        tauMin = std::max (2, (int) std::floor (fs / maxHz));
        tauMax = (int) std::ceil (fs / minHz) + 2;
        window = tauMax;                      // fenêtre d'intégration = 1 période de la note la plus grave
        diff.assign ((size_t) tauMax + 2, 0.f);
        cmnd.assign ((size_t) tauMax + 2, 1.f);
    }

    // Nombre d'échantillons nécessaires dans 'frame' (les plus récents à la fin).
    int frameSize() const noexcept { return window + tauMax + 1; }

    Result analyze (const float* frame) noexcept
    {
        Result r;
        const int W = window;

        // 1) fonction de différence
        for (int tau = 1; tau <= tauMax; ++tau)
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
        for (int tau = 1; tau <= tauMax; ++tau)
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
            // pas de minimum franc : minimum global, probablement non voisé
            best = tauMin;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (cmnd[(size_t) tau] < cmnd[(size_t) best]) best = tau;
        }

        r.aperiodicity = cmnd[(size_t) best];
        r.voiced = r.aperiodicity < 0.30f;

        // 4) interpolation parabolique
        float tauF = (float) best;
        if (best > 1 && best < tauMax)
        {
            const float s0 = cmnd[(size_t) best - 1], s1 = cmnd[(size_t) best], s2 = cmnd[(size_t) best + 1];
            const float den = s0 - 2.f * s1 + s2;
            if (std::abs (den) > 1e-12f) tauF += 0.5f * (s0 - s2) / den;
        }
        r.hz = (float) (fs / tauF);
        return r;
    }

private:
    double fs = 48000.0;
    float thresh = 0.15f;
    int tauMin = 2, tauMax = 700, window = 700;
    std::vector<float> diff, cmnd;
};

} // namespace makam_v01
