// RandGuitar : chaîne d'effets guitare sur le moteur d'événements partagé (C++ pur).
//   entrée -> [détecteur d'attaques partagé] -> distorsion aléatoire <-> découpeur granulaire (ordre réglable) -> sortie
// Latence constante : Oversampler::kLatency (28 échantillons), que la distorsion soit active ou non.
#pragma once

#include "RandDistortion.h"
#include "RandGranular.h"
#include "RandOnset.h"

namespace rnd
{

struct GuitarParams
{
    int order = 0;               // 0 : distorsion -> granulaire ; 1 : granulaire -> distorsion
    double outDb = 0.0;
    double attackGateDb = -50.0; // seuil des attaques (mode Attaque)
    double attackSens = 95.0;    // % : 0 = rapport 3 (peu sensible), 100 = 1,25 (très sensible)
    DistortionParams dist;
    GranularParams gran;
};

class RandGuitar
{
public:
    static constexpr int kLatency = Oversampler::kLatency;

    void prepare (double sampleRate, int oversampling)
    {
        sr = sampleRate;
        onset.prepare (sr);
        dist.prepare (sr, oversampling);
        gran.prepare (sr);
    }

    void setOversampling (int factor) { dist.prepare (sr, factor); }
    int oversampling() const noexcept { return dist.oversampling(); }

    void setParams (const GuitarParams& p) noexcept
    {
        P = p;
        dist.setParams (p.dist);
        gran.setParams (p.gran);
        onset.setRatio (3.0 - 1.75 * clampd (p.attackSens * 0.01, 0.0, 1.0));
    }

    // Reset des événements (bouton Reset) ; le tampon granulaire est conservé.
    void resetEvents() noexcept
    {
        dist.resetEvents();
        gran.resetEvents();
    }

    // Lancement du transport : comme RandLFO, reset si Graine fixe ou mode Tempo (module par module).
    void transportStarted() noexcept
    {
        if (P.dist.clock.seedlock > 0.5 || P.dist.clock.mode == 1) dist.resetEvents();
        if (P.gran.clock.seedlock > 0.5 || P.gran.clock.mode == 1) gran.resetEvents();
    }

    void process (double& l, double& r, EventContext ctx) noexcept
    {
        if (! std::isfinite (l)) l = 0.0;
        if (! std::isfinite (r)) r = 0.0;
        ctx.onset = onset.push (0.5 * (l + r), std::pow (10.0, P.attackGateDb / 20.0));
        lastOnset = ctx.onset;
        if (P.order == 0) { dist.process (l, r, ctx); gran.process (l, r, ctx); }
        else              { gran.process (l, r, ctx); dist.process (l, r, ctx); }
        const double g = std::pow (10.0, P.outDb / 20.0);
        l *= g; r *= g;
    }

    const RandDistortion& distortion() const noexcept { return dist; }
    const RandGranular& granular() const noexcept { return gran; }
    bool onsetNow() const noexcept { return lastOnset; }

private:
    GuitarParams P;
    double sr = 48000.0;
    OnsetDetector onset;
    RandDistortion dist;
    RandGranular gran;
    bool lastOnset = false;
};

} // namespace rnd
