// Distorsion aléatoire (RandGuitar, module 2a). Chaque événement tire une courbe de transfert :
//   famille (poids) : 0 saturation douce (tanh), 1 écrêtage dur, 2 wavefolder, 3 asymétrique (biais),
//                     4 redresseur (demi / double alternance), 5 réduction de bits + de fréquence, 6 Silence (signal sec)
//   puis drive (dB), biais, tonalité (passe-bas après la courbe), paramètre auxiliaire, fréquence du repliement.
// Jonctions : pendant le Lissage, la guitare passe par l'ancienne ET la nouvelle courbe (chacune avec son filtre de
// tonalité), fondu demi-cosinus entre les deux sorties. Suréchantillonnage x1/x2/x4 (latence constante 28).
// Compensation de niveau (option) : calculée à la création de l'événement sur une sinusoïde de référence
// (pas d'asservissement : pas de pompage). Anti-continu 5 Hz, garde-fous NaN.
#pragma once

#include "RandEvents.h"
#include "RandOversampler.h"

namespace rnd
{

enum DistFamily : int { DistSoft = 0, DistHard, DistFold, DistAsym, DistRect, DistCrush, DistSilence, DistFamilyCount };

struct DistortionParams
{
    bool enabled = true;
    EventClockParams clock;
    double weights[DistFamilyCount] = { 100, 60, 40, 60, 30, 20, 0 };
    double driveLo = 6.0, driveHi = 30.0;      // dB
    double biasMax = 40.0;                     // % (biais tiré dans ± biasMax)
    double toneLo = 2000.0, toneHi = 12000.0;  // Hz (coupure du passe-bas après la courbe)
    bool levelComp = true;
    double mix = 100.0;                        // %
    double outDb = 0.0;
};

// Courbe d'un événement (statique) + son filtre de tonalité
struct DistCurve
{
    int family = DistSilence;
    double drive = 1.0, bias = 0.0, aux = 0.0;
    double crushBits = 8.0, holdStep = 1.0;   // pas de maintien (échantillons suréchantillonnés)
    double comp = 1.0;
    // passe-bas 2 pôles (par canal)
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] {}, z2[2] {};
    double holdVal[2] {}, holdPhase[2] {};
    double dcR = 0.9999, dcx[2] {}, dcy[2] {};   // anti-continu par courbe (redresseur, biais, repli)

    double shape (double x) const noexcept
    {
        const double u = x * drive;
        switch (family)
        {
            case DistSoft:  return std::tanh (u);
            case DistHard:  return clampd (u, -1.0, 1.0);
            case DistFold:  return fold11 (u + bias);           // repli réfléchissant du moteur (fold)
            case DistAsym:  { const double b = 3.0 * bias; return std::tanh (u + b) - std::tanh (b); }
            case DistRect:  { const double t = std::tanh (u); return aux < 0.5 ? (t > 0.0 ? t : 0.0) : std::fabs (t); }
            case DistCrush: { const double q = std::pow (2.0, crushBits - 1.0); return std::round (clampd (u, -1.0, 1.0) * q) / q; }
            default:        return x;  // Silence : signal sec
        }
    }

    double process (double x, int ch) noexcept
    {
        double y;
        if (family == DistCrush)
        {
            // réduction de fréquence : échantillonneur-bloqueur
            holdPhase[ch] += 1.0;
            if (holdPhase[ch] >= holdStep) { holdPhase[ch] -= holdStep; holdVal[ch] = shape (x); }
            y = holdVal[ch];
        }
        else
            y = shape (x);
        if (family == DistSilence)
            return y;  // sec : ni tonalité, ni compensation, ni anti-continu
        if (family == DistRect || family == DistAsym || family == DistFold)
        {
            const double o = y - dcx[ch] + dcR * dcy[ch];
            dcx[ch] = y; dcy[ch] = std::isfinite (o) ? o : 0.0;
            y = dcy[ch];
        }
        y *= comp;
        const double o = b0 * y + z1[ch];
        z1[ch] = b1 * y - a1 * o + z2[ch];
        z2[ch] = b2 * y - a2 * o;
        return o;
    }

    void setTone (double fc, double fs) noexcept
    {
        fc = std::fmin (fc, 0.45 * fs);
        const double w = 2 * kPi * fc / fs, al = std::sin (w) / (2 * 0.7071), c = std::cos (w), a0 = 1 + al;
        b0 = (1 - c) * 0.5 / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
};

class RandDistortion
{
public:
    void prepare (double sampleRate, int oversampling)
    {
        sr = sampleRate;
        osFactor = oversampling;
        for (auto& o : osL) { o.prepare (osFactor); }
        clock.prepare (sr);
        dryDelay.assign ((size_t) Oversampler::kLatency + 1, 0.0);
        dryDelayR = dryDelay;
        reset();
    }

    void reset()
    {
        for (auto& o : osL) o.reset();
        cur = DistCurve(); old = DistCurve();
        cur.setTone (20000.0, sr * osFactor);
        cur.dcR = std::exp (-2.0 * kPi * 5.0 / (sr * osFactor));
        old = cur;
        std::fill (dryDelay.begin(), dryDelay.end(), 0.0);
        std::fill (dryDelayR.begin(), dryDelayR.end(), 0.0);
        pDel = 0;
        clock.reset (seedfrom (P.clock.seed));
    }

    void resetEvents() noexcept { clock.resetFromParams (P.clock); }
    void setParams (const DistortionParams& p) noexcept { P = p; }
    const DistortionParams& params() const noexcept { return P; }
    int oversampling() const noexcept { return osFactor; }

    // stéréo, en place ; la sortie est retardée de Oversampler::kLatency (signal sec aligné)
    void process (double& l, double& r, const EventContext& ctx) noexcept
    {
        if (clock.tick (P.clock, ctx))
            newEvent();
        const double inL = std::isfinite (l) ? l : 0.0, inR = std::isfinite (r) ? r : 0.0;

        // signal sec retardé (aligné sur la latence du suréchantillonnage)
        dryDelay[(size_t) pDel] = inL;
        dryDelayR[(size_t) pDel] = inR;
        pDel = (pDel + 1) % (int) dryDelay.size();
        const double dL = dryDelay[(size_t) pDel], dR = dryDelayR[(size_t) pDel];

        double upL[4], upR[4], wL[4], wR[4];
        osL[0].up (inL, upL);
        osL[1].up (inR, upR);
        const int F = osFactor;
        const double g = clock.fadeIn();
        const bool fading = clock.fading();
        for (int k = 0; k < F; ++k)
        {
            double a = cur.process (upL[k], 0), b = cur.process (upR[k], 1);
            if (fading)
            {
                a = old.process (upL[k], 0) * (1.0 - g) + a * g;
                b = old.process (upR[k], 1) * (1.0 - g) + b * g;
            }
            wL[k] = a; wR[k] = b;
        }
        const double yL = osL[2].down (wL), yR = osL[3].down (wR);

        const double m = P.enabled ? clampd (P.mix * 0.01, 0.0, 1.0) : 0.0;
        const double out = std::pow (10.0, P.outDb / 20.0);
        l = P.enabled ? out * (dL * (1.0 - m) + yL * m) : dL;
        r = P.enabled ? out * (dR * (1.0 - m) + yR * m) : dR;
        if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0; reset(); }
    }

    const DistCurve& currentCurve() const noexcept { return cur; }
    int64_t eventCount() const noexcept { return clock.eventCount(); }

private:
    void newEvent() noexcept
    {
        // l'événement courant devient l'ancien (il continue pendant le fondu, avec son filtre)
        old = cur;
        DistCurve c = cur;  // le nouveau filtre part de l'état de l'ancien (continuité)
        // tirages, ordre fixe : famille, drive, biais, tonalité, auxiliaire, repliement
        const double u1 = clock.draw(), u2 = clock.draw(), u3 = clock.draw(), u4 = clock.draw(), u5 = clock.draw(), u6 = clock.draw();
        double tot = 0.0;
        for (double w : P.weights) tot += maxd (0.0, w);
        int fam = DistSilence;
        if (tot > 0.0)
        {
            double acc = 0.0;
            fam = DistFamilyCount - 1;
            for (int i = 0; i < DistFamilyCount; ++i)
            {
                acc += maxd (0.0, P.weights[i]);
                if (u1 * tot < acc) { fam = i; break; }
            }
        }
        c.family = fam;
        const double dlo = mind (P.driveLo, P.driveHi), dhi = maxd (P.driveLo, P.driveHi);
        c.drive = std::pow (10.0, (dlo + (dhi - dlo) * u2) / 20.0);
        c.bias = (2.0 * u3 - 1.0) * clampd (P.biasMax * 0.01, 0.0, 1.0) * 0.5;
        const double tlo = maxd (200.0, mind (P.toneLo, P.toneHi)), thi = maxd (tlo, maxd (P.toneLo, P.toneHi));
        c.setTone (tlo * std::pow (thi / tlo, u4), sr * osFactor);
        c.aux = u5;
        c.crushBits = 3.0 + std::floor (u5 * 8.0);                   // 3 à 10 bits
        const double holdHz = 2000.0 * std::pow (8.0, u6);           // 2 à 16 kHz
        c.holdStep = maxd (1.0, sr * osFactor / holdHz);
        c.comp = P.levelComp ? levelCompensation (c) : 1.0;
        cur = c;
    }

    // rapport de niveau de la courbe sur une sinusoïde de référence d'amplitude kRefAmp (niveau moyen typique
    // d'une guitare DI pendant la tenue des notes, réglé sur la guitare de synthèse des tests)
    static double levelCompensation (const DistCurve& c) noexcept
    {
        if (c.family == DistSilence) return 1.0;
        double si = 0.0, so = 0.0, mean = 0.0;
        double ys[64];
        for (int i = 0; i < 64; ++i)
        {
            const double x = kRefAmp * std::sin (2.0 * kPi * (i + 0.5) / 64.0);
            ys[i] = c.shape (x);
            mean += ys[i];
            si += x * x;
        }
        mean /= 64.0;
        for (double y : ys) so += (y - mean) * (y - mean);  // sans la composante continue (filtrée en sortie)
        if (so < 1e-12) return 1.0;
        return clampd (std::sqrt (si / so), 0.05, 4.0);
    }

    static constexpr double kRefAmp = 0.10;
    DistortionParams P;
    double sr = 48000.0;
    int osFactor = 4;
    Oversampler osL[4];  // montée L, montée R, descente L, descente R
    EventClock clock;
    DistCurve cur, old;
    std::vector<double> dryDelay, dryDelayR;
    int pDel = 0;
};

} // namespace rnd
