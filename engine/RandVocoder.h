// Vocodeur à banc de filtres (C++ pur, sans JUCE).
// Modulateur : entrée externe (guitare), mono. Porteuse : sortie stéréo de RandSynth.
//
// Pour chaque bande b (centres répartis en log entre fmin et fmax) :
//   env_b  = suiveur d'enveloppe (attaque/release) sur le modulateur filtré
//   car_b  = porteuse filtrée (même banc, décalé de `formant` demi-tons)
//   sortie = somme_b car_b * env_b * g_b,  g_b = (enveloppe de car_b + eps)^(-aplatissement)
// L'aplatissement de la porteuse rend chaque bande de la porteuse à peu près constante : une porteuse
// pauvre en harmoniques (drone grave) remplit alors tout le banc et la guitare reste intelligible.
// Les filtres sont des passe-bande RBJ (gain 0 dB au centre) cascadés deux fois (4e ordre).
//
// Source de pilotage (v0.6) : les enveloppes des bandes viennent
//   - de la guitare (modulateur externe, comme avant) ;
//   - de formants de voyelles (A E I O U, table de formants de voix d'homme de Csound) balayés par un LFO propre
//     au vocodeur : le synthé « parle » sans guitare ;
//   - de bruit : chaque bande s'ouvre ou se ferme au hasard (échantillonné-bloqué, durées tirées autour de
//     1 / vitesse), avec une probabilité d'ouverture = densité ; lissé par Attaque / Release.
// Pour les sources internes, la bande b reçoit l'enveloppe qu'aurait un bruit blanc de même puissance que la
// porteuse (racine de puissance × fc / (Q·fs)), multipliée par la forme (0..1) : le calibrage du niveau reste
// celui du mode guitare, et le niveau suit la porteuse (le niveau auto se cale sur elle au lieu du modulateur).
// Les formants peuvent en plus être modulés par le RandLFO (setFormantMod), sans le lissage de 20 ms du potard.
#pragma once

#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wfloat-equal"
#endif

#include "RandEngine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace rnd
{

struct VocoderParams
{
    bool enabled = false;
    int bands = 16;            // 8, 16, 24 ou 32
    double fmin = 100.0;       // Hz
    double fmax = 8000.0;      // Hz
    double width = 1.0;        // largeur relative des bandes (1 = bandes jointives)
    double attackMs = 5.0;
    double releaseMs = 60.0;
    double formant = 0.0;      // demi-tons, décalage du banc de la porteuse
    double flatten = 50.0;     // % d'aplatissement de la porteuse
    double sibilance = 0.0;    // % de hautes fréquences du modulateur passées directement
    double mix = 100.0;        // % : 0 = synthé seul, 100 = synthé vocodé
    double gainDb = 0.0;
    bool autoLevel = true;     // le vocodé suit le niveau du modulateur (RMS lent, boucle ouverte)

    // source de pilotage
    int source = 0;            // 0 guitare, 1 voyelles (LFO), 2 bruit
    double vowel = 0.0;        // % : position centrale, 0 = A, 25 = E, 50 = I, 75 = O, 100 = U
    double vowelRate = 0.5;    // Hz
    double vowelDepth = 50.0;  // % : 100 = ±2 voyelles autour de la position centrale
    int vowelShape = 0;        // 0 sinus, 1 triangle, 2 aléatoire lissé
    double noiseRate = 4.0;    // Hz : changements par seconde et par bande (en moyenne)
    double noiseDensity = 50.0;// % : probabilité qu'une bande soit ouverte
    double seed = 1.0;         // graine des sources internes (avec seedlock : reproductible)
    bool seedlock = true;
};

enum VocSource : int { VocGuitar = 0, VocVowels = 1, VocNoise = 2, VocFlat = 3 /* tests : forme plate */ };

class RandVocoder
{
public:
    static constexpr int kMaxBands = 32;
    static constexpr int kCtl = 16;  // période de calcul des gains d'aplatissement (échantillons)

    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        configured = false;
        reset();
    }

    void reset() noexcept
    {
        for (auto& b : mod) b.clear();
        for (auto& c : car) for (auto& b : c) b.clear();
        env.fill (0.0);
        envCar[0].fill (0.0);
        envCar[1].fill (0.0);
        gCur[0].fill (1.0); gCur[1].fill (1.0);
        gStep[0].fill (0.0); gStep[1].fill (0.0);
        sib[0].clear(); sib[1].clear();
        ctl = 0;
        msMod = msWet = msCar = msCarFast = 0.0;
        pkWet = pkCar = 0.0;
        // sources internes : le niveau auto part de -18 dB et remonte (2 s) ; partir de 0 dB faisait monter les
        // premières crêtes à 1,9 (facteur de crête du vocodé aplati) avant que la contrainte de crête n'agisse
        agcLog = P.source != VocGuitar && P.autoLevel ? std::log (0.125) : 0.0;
        agc = std::exp (agcLog); agcStep = 0.0;
        vPhase = 0.0; vRndA = 0.0; vRndB = 0.0;
        for (int b = 0; b < kMaxBands; ++b) { nTimer[(size_t) b] = 0; nTarget[(size_t) b] = 0.0; shape[(size_t) b] = 0.0; }
        reseed();
    }

    // Sources internes : nouvelle suite aléatoire (graine fixe) ou suite continuée (graine libre).
    // Appelé à la mise en marche, au bouton Reset du LFO et au lancement du transport (comme le LFO).
    void reseed() noexcept
    {
        if (P.seedlock) rng = seedfrom (P.seed * 3.0 + 104729.0);
        else if (rng <= 0) rng = seedfrom (P.seed + 104729.0);
        vRndA = 2.0 * lcg (rng) - 1.0; vRndB = 2.0 * lcg (rng) - 1.0;
        vPhase = 0.0;
        for (int b = 0; b < kMaxBands; ++b) nTimer[(size_t) b] = 0;
    }

    // Modulation des formants par le RandLFO, en demi-tons (ajoutée au potard, total borné à ±24)
    void setFormantMod (double semitones) noexcept { fMod = semitones; }

    // À appeler une fois par bloc. Fréquences, largeur et formants glissent vers leur cible (~20 ms) :
    // les filtres sont recalculés progressivement, sans saut. Un changement du nombre de bandes remet le banc à zéro.
    void update (const VocoderParams& p) noexcept
    {
        P = p;
        const int nb = p.bands <= 8 ? 8 : p.bands <= 16 ? 16 : p.bands <= 24 ? 24 : 32;
        const double nyq = 0.45 * sr;
        tLo = std::fmin (std::fmax (20.0, std::fmin (p.fmin, p.fmax)), nyq * 0.5);
        tHi = std::fmin (std::fmax (tLo * 1.5, std::fmax (p.fmin, p.fmax)), nyq);
        tWidth = std::fmax (0.25, p.width);
        tFormant = p.formant;
        if (! configured || nb != nBands)
        {
            nBands = nb;
            if (configured)
                reset();  // nouveau banc : on repart de zéro (les enveloppes remontent avec l'attaque)
            sLo = tLo; sHi = tHi; sWidth = tWidth; sFormant = tFormant;
            configure();
            configured = true;
        }
        flatNow = std::fmin (1.0, std::fmax (0.0, p.flatten * 0.01));
        updateTiltAndLevel();
        aAtt = std::exp (-1.0 / (std::fmax (0.1, p.attackMs) * 0.001 * sr));
        aRel = std::exp (-1.0 / (std::fmax (1.0, p.releaseMs) * 0.001 * sr));
        aCar = std::exp (-1.0 / (0.020 * sr));     // enveloppe de la porteuse : descente 20 ms
        aCarUp = std::exp (-1.0 / (0.0005 * sr));  // montée 0,5 ms
        aMs = 1.0 - std::exp (-1.0 / (2.0 * sr));                 // puissances moyennes : 2 s
        aAgc = 1.0 - std::exp (-(double) kCtl / (2.0 * sr));      // gain auto : lissage 2 s (les nuances de jeu restent)
        gain = std::pow (10.0, p.gainDb / 20.0);
        aGlide = 1.0 - std::exp (-(double) kCtl / (0.020 * sr));
        aCarFast = 1.0 - std::exp (-1.0 / (0.030 * sr));          // puissance de la porteuse pour les sources internes
        aPk = std::exp (-1.0 / (1.0 * sr));                        // retombée des crêtes : 1 s
        aAgcFast = 1.0 - std::exp (-(double) kCtl / (0.050 * sr));
        if (p.source != prevSource)
        {
            if (prevSource == VocGuitar && p.source != VocGuitar && p.autoLevel) agcLog = std::fmin (agcLog, std::log (0.125));
            prevSource = p.source;
            for (int b = 0; b < kMaxBands; ++b) nTimer[(size_t) b] = 0;
        }
    }

    // modulateur mono ; porteuse et sortie stéréo
    void process (double m, double cL, double cR, double& outL, double& outR) noexcept
    {
        if (! std::isfinite (m)) m = 0.0;
        const double flat = flatNow;
        const bool ctlTick = (ctl == 0);
        const bool internal = P.source != VocGuitar;
        const double pc = 0.5 * (cL * cL + cR * cR);
        msCar += aMs * (pc - msCar);
        msCarFast += aCarFast * (pc - msCarFast);
        if (ctlTick)
        {
            glide();
            const double ft = std::fmax (-24.0, std::fmin (24.0, sFormant + fMod));
            if (std::fabs (ft - fApplied) > 1e-3)
                configureCarrier (ft);
            if (internal)
                updateInternal();
        }
        double yL = 0.0, yR = 0.0;
        for (int b = 0; b < nBands; ++b)
        {
            const size_t bi = (size_t) b;
            const double am = internal ? shape[bi] * std::sqrt (msCarFast * bandPow[bi]) : std::fabs (mod[bi].process (m));
            double& e = env[bi];
            e = am > e ? aAtt * e + (1.0 - aAtt) * am : aRel * e + (1.0 - aRel) * am;

            const double xl = car[0][bi].process (cL);
            const double xr = car[1][bi].process (cR);
            // enveloppe de la porteuse : montée rapide (le gain d'aplatissement retombe avant une crête), descente 20 ms
            for (int ch = 0; ch < 2; ++ch)
            {
                const double a = std::fabs (ch == 0 ? xl : xr);
                double& ec = envCar[(size_t) ch][bi];
                ec = a > ec ? aCarUp * ec + (1.0 - aCarUp) * a : aCar * ec + (1.0 - aCar) * a;
            }
            if (ctlTick)
                for (int ch = 0; ch < 2; ++ch)
                {
                    // gain d'aplatissement visé dans kCtl échantillons, rampe linéaire entre deux calculs
                    // plafonné à +20 dB : entre les harmoniques d'une porteuse tonale, une bande presque vide
                    // serait sinon amplifiée jusqu'à +34 dB (bruit, crêtes)
                    const double target = flat > 0.0 ? std::fmin (kMaxFlatGain, std::pow ((envCar[(size_t) ch][bi] + kEps) / kRef, -flat)) : 1.0;
                    gStep[(size_t) ch][bi] = (target - gCur[(size_t) ch][bi]) / kCtl;
                }
            gCur[0][bi] += gStep[0][bi];
            gCur[1][bi] += gStep[1][bi];
            const double et = e * tilt[bi];
            yL += xl * et * gCur[0][bi];
            yR += xr * et * gCur[1][bi];
        }
        ctl = (ctl + 1) % kCtl;

        const double k = makeup * bandNorm;  // calibré par le test de planéité (bruit / bruit = 0 dB)
        double wL = yL * k, wR = yR * k;

        // niveau auto : gain = sqrt(puissance modulateur / puissance vocodé brut), lissé en log sur ~0,5 s ;
        // figé quand le modulateur se tait (pas de remontée de bruit). Boucle ouverte : mesure avant correction.
        msMod += aMs * (m * m - msMod);
        msWet += aMs * (0.5 * (wL * wL + wR * wR) - msWet);
        const double msRef = internal ? msCar : msMod;   // sources internes : le vocodé suit la porteuse
        if (internal)
        {
            // crêtes (montée immédiate, retombée 1 s), mesurées avant correction
            const double aw = std::fmax (std::fabs (wL), std::fabs (wR)), ac = std::fmax (std::fabs (cL), std::fabs (cR));
            pkWet = aw > pkWet ? aw : pkWet * aPk;
            pkCar = ac > pkCar ? ac : pkCar * aPk;
        }
        if (ctlTick && P.autoLevel && msRef > 1.0e-7)   // référence au-dessus de -70 dBFS
        {
            double t = std::sqrt (msRef / (msWet + 1.0e-20));
            // Sources internes : sans dépasser la crête de la porteuse. Un drone aplati devient presque un train
            // d'impulsions (facteur de crête du vocodé 13 à 34 dB, contre 6,5 pour le drone) : caler seulement
            // les RMS faisait monter les crêtes à +15..+27 dBFS, dans le plafond doux (crête 2,0 mesurée).
            bool fast = false;
            if (internal && pkWet > 1.0e-9 && pkCar / pkWet < t)
            {
                t = pkCar / pkWet;
                fast = true;   // la contrainte de crête baisse le gain vite (50 ms) ; il remonte en 2 s
            }
            const double lt = std::log (std::fmin (16.0, std::fmax (1.0 / 64.0, t)));
            agcLog += ((fast && lt < agcLog) ? aAgcFast : aAgc) * (lt - agcLog);
            agcStep = (std::exp (agcLog) - agc) / kCtl;
        }
        else if (ctlTick)
            agcStep = ((P.autoLevel ? std::exp (agcLog) : 1.0) - agc) / kCtl;
        agc += agcStep;
        wL *= agc;
        wR *= agc;
        if (P.sibilance > 0.0 && ! internal)
        {
            const double s = P.sibilance * 0.01;
            wL += s * sib[0].process (m);
            wR += s * sib[1].process (m);
        }
        const double mx = std::fmin (1.0, std::fmax (0.0, P.mix * 0.01));
        outL = ceilingSoft (gain * ((1.0 - mx) * cL + mx * wL));
        outR = ceilingSoft (gain * ((1.0 - mx) * cR + mx * wR));
        if (! std::isfinite (outL) || ! std::isfinite (outR))
        {
            outL = outR = 0.0;
            reset();
        }
    }

    int numBands() const noexcept { return nBands; }
    double bandEnvelope (int b) const noexcept { return env[(size_t) b]; }
    double bandCentre (int b) const noexcept { return centre[(size_t) b]; }
    double bandShape (int b) const noexcept { return shape[(size_t) b]; }   // forme interne (0..1)
    double currentVowel() const noexcept { return vowelPos; }          // 0..4 (A..U), source voyelles
    double currentFormant() const noexcept { return fApplied; }        // demi-tons appliqués (potard + LFO)

private:
    void configure() noexcept
    {
        const int nb = nBands;
        const double ratio = std::pow (sHi / sLo, 1.0 / (nb - 1));
        // largeur 1 = bandes jointives (largeur nominale = écart entre centres). Mesuré : c'est le meilleur
        // compromis planéité / netteté des formants à 16 et 32 bandes ; élargir fait interférer les bandes voisines.
        const double bwOct = std::log2 (ratio) * sWidth;
        const double q = 1.0 / (2.0 * std::sinh (std::log (2.0) / 2.0 * bwOct));
        qBand = q;
        for (int b = 0; b < nb; ++b)
        {
            const double fc = sLo * std::pow (ratio, b);
            centre[(size_t) b] = fc;
            mod[(size_t) b].setBandpass (fc, q, sr);
            // enveloppe qu'aurait un bruit blanc de puissance 1 dans la bande : cascade de deux passe-bande à
            // 0 dB, bande équivalente π·fc / (4Q), rapportée à fs/2 ; facteur kInternalCal mesuré (voir
            // tests/test_vocoder.cpp) pour que le suiveur attaque / release donne le même niveau qu'en mode guitare
            bandPow[(size_t) b] = kInternalCal * kInternalCal * fc * enbw (q) / (0.5 * sr);
        }
        configureCarrier (std::fmax (-24.0, std::fmin (24.0, sFormant + fMod)));
        // la puissance de sortie décroît comme 1/N (bandes plus étroites) : compensée en amplitude par sqrt(N)
        bandNorm = std::sqrt ((double) nb / 16.0 / sWidth);  // bandes élargies : plus de recouvrement, compensé
        sib[0].setHighpass (sHi, 0.7071, sr);
        sib[1].b0 = sib[0].b0; sib[1].b1 = sib[0].b1; sib[1].b2 = sib[0].b2; sib[1].a1 = sib[0].a1; sib[1].a2 = sib[0].a2;
        updateTiltAndLevel();
    }

    // Largeur de bande équivalente (en unités de fc) de la cascade de deux passe-bande de facteur Q :
    // ∫ |H(x)|^4 dx, H(x) = (jx/Q) / (1 − x² + jx/Q). Intégrée numériquement une fois (table en log Q).
    double enbw (double q) noexcept
    {
        if (! enbwReady)
        {
            for (int i = 0; i < kEnbwN; ++i)
            {
                const double qq = std::exp (std::log (0.2) + (std::log (40.0) - std::log (0.2)) * i / (kEnbwN - 1));
                double acc = 0.0;
                // x = e^u, dx = x du, u de -8 à 8
                const int steps = 4000;
                const double du = 16.0 / steps;
                for (int k = 0; k < steps; ++k)
                {
                    const double x = std::exp (-8.0 + (k + 0.5) * du);
                    const double re = 1.0 - x * x, im = x / qq;
                    const double h2 = (im * im) / (re * re + im * im);
                    acc += h2 * h2 * x * du;
                }
                enbwTab[(size_t) i] = acc;
            }
            enbwReady = true;
        }
        const double t = (std::log (std::fmin (40.0, std::fmax (0.2, q))) - std::log (0.2)) / (std::log (40.0) - std::log (0.2)) * (kEnbwN - 1);
        const int i = std::min (kEnbwN - 2, (int) t);
        const double f = t - i;
        return enbwTab[(size_t) i] * (1.0 - f) + enbwTab[(size_t) i + 1] * f;
    }

    void configureCarrier (double formantSt) noexcept
    {
        fApplied = formantSt;
        const double nyq = 0.45 * sr;
        const double shift = std::pow (2.0, formantSt / 12.0);
        for (int b = 0; b < nBands; ++b)
        {
            const double fcC = std::fmin (centre[(size_t) b] * shift, nyq);
            for (int ch = 0; ch < 2; ++ch)
                car[(size_t) ch][(size_t) b].setBandpass (fcC, qBand, sr);
        }
    }

    // Formes internes (0..1 par bande), une fois par période de contrôle
    void updateInternal() noexcept
    {
        const double dt = (double) kCtl / sr;
        if (P.source == VocVowels)
        {
            // LFO du vocodeur
            vPhase += std::fmax (0.0, P.vowelRate) * dt;
            while (vPhase >= 1.0)
            {
                vPhase -= 1.0;
                vRndA = vRndB; vRndB = 2.0 * lcg (rng) - 1.0;
            }
            double y;
            switch (P.vowelShape)
            {
                case 1:  y = vPhase < 0.5 ? 4.0 * vPhase - 1.0 : 3.0 - 4.0 * vPhase; break;
                case 2:  y = vRndA + (vRndB - vRndA) * 0.5 * (1.0 - std::cos (3.141592653589793 * vPhase)); break;
                default: y = std::sin (2.0 * 3.141592653589793 * vPhase); break;
            }
            // position dans A E I O U (0..4), réfléchie aux bords
            double pos = std::fmin (100.0, std::fmax (0.0, P.vowel)) * 0.04 + std::fmin (100.0, std::fmax (0.0, P.vowelDepth)) * 0.02 * y;
            while (pos < 0.0 || pos > 4.0) pos = pos < 0.0 ? -pos : 8.0 - pos;
            vowelPos = pos;
            const int i0 = std::min (3, (int) std::floor (pos));
            const double t = pos - i0;
            double mx = 1e-9;
            for (int b = 0; b < nBands; ++b)
            {
                const double f = centre[(size_t) b];
                // largeur de bande vue : au moins la moitié de la bande du vocodeur (sinon un formant étroit
                // tombe entre deux centres et disparaît)
                const double bwMin = 0.5 * f / qBand;
                double a = 0.0;
                for (int k = 0; k < 5; ++k)
                {
                    const double F = std::exp ((1.0 - t) * std::log (kVowelF[i0][k]) + t * std::log (kVowelF[i0 + 1][k]));
                    const double A = std::pow (10.0, ((1.0 - t) * kVowelA[i0][k] + t * kVowelA[i0 + 1][k]) / 20.0);
                    const double B = std::fmax (bwMin, (1.0 - t) * kVowelB[i0][k] + t * kVowelB[i0 + 1][k]);
                    const double x = (f - F) / (0.5 * B);
                    a += A / (1.0 + x * x);
                }
                shape[(size_t) b] = a;
                mx = std::fmax (mx, a);
            }
            for (int b = 0; b < nBands; ++b) shape[(size_t) b] = std::fmax (0.003, shape[(size_t) b] / mx);
        }
        else if (P.source == VocFlat)
        {
            for (int b = 0; b < nBands; ++b) shape[(size_t) b] = 1.0;
        }
        else if (P.source == VocNoise)
        {
            const double rate = std::fmax (0.05, P.noiseRate);
            const double dens = std::fmin (100.0, std::fmax (0.0, P.noiseDensity)) * 0.01;
            for (int b = 0; b < nBands; ++b)
            {
                int& tm = nTimer[(size_t) b];
                tm -= kCtl;
                if (tm <= 0)
                {
                    const bool open = lcg (rng) < dens;
                    const double amp = 0.3 + 0.7 * lcg (rng);
                    nTarget[(size_t) b] = open ? amp : 0.0;
                    tm = std::max (kCtl, (int) std::lround ((0.5 + lcg (rng)) / rate * sr));
                }
                shape[(size_t) b] = nTarget[(size_t) b];
            }
        }
    }

    void updateTiltAndLevel() noexcept
    {
        // compensation de pente : à Q constant, une bande transmet une énergie proportionnelle à sa largeur
        // (donc à sa fréquence). La part non aplatie de la porteuse est corrigée par (fc / 1 kHz)^-(1 - a)/2.
        for (int b = 0; b < nBands; ++b)
            tilt[(size_t) b] = std::pow (centre[(size_t) b] / 1000.0, -(1.0 - flatNow) * 0.5);
        // niveau : calibré par mesure (modulateur et porteuse de bruit blanc, porteuse à -10 dBFS RMS, 100 Hz - 8 kHz)
        // pour que la sortie ait le niveau du modulateur, quels que soient le nombre de bandes et l'aplatissement
        const double f = flatNow * 100.0;
        const double ldb = (-37.4 + 0.001 * f) + (-1.35 + 0.0295 * f) * std::log2 ((double) nBands / 16.0);
        makeup = std::pow (10.0, -ldb / 20.0);
    }

    // glissement des réglages du banc, une fois par période de contrôle
    void glide() noexcept
    {
        auto step = [this] (double& v, double t, bool logDomain)
        {
            if (v == t) return false;
            if (logDomain) v = std::exp (std::log (v) + aGlide * (std::log (t) - std::log (v)));
            else v += aGlide * (t - v);
            if (std::fabs (logDomain ? std::log (t / v) : t - v) < 1e-4) v = t;
            return true;
        };
        bool ch = step (sLo, tLo, true);
        ch = step (sHi, tHi, true) || ch;
        ch = step (sWidth, tWidth, true) || ch;
        ch = step (sFormant, tFormant, false) || ch;
        if (ch)
            configure();
    }

    // plafond doux : transparent jusqu'à 1, ne dépasse jamais 2 (+6 dB)
    static double ceilingSoft (double x) noexcept
    {
        const double a = std::fabs (x);
        return a <= 1.0 ? x : std::copysign (1.0 + std::tanh (a - 1.0), x);
    }

    struct Biquad
    {
        double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1[2] {}, z2[2] {};  // deux étages identiques en cascade (TDF II)

        void clear() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }

        void setBandpass (double f, double q, double fs) noexcept
        {
            const double w = 2.0 * 3.141592653589793 * f / fs;
            const double al = std::sin (w) / (2.0 * q);
            const double a0 = 1.0 + al;
            b0 = al / a0; b1 = 0.0; b2 = -al / a0;
            a1 = -2.0 * std::cos (w) / a0; a2 = (1.0 - al) / a0;
        }

        void setHighpass (double f, double q, double fs) noexcept
        {
            const double w = 2.0 * 3.141592653589793 * f / fs;
            const double al = std::sin (w) / (2.0 * q), c = std::cos (w);
            const double a0 = 1.0 + al;
            b0 = (1.0 + c) * 0.5 / a0; b1 = -(1.0 + c) / a0; b2 = b0;
            a1 = -2.0 * c / a0; a2 = (1.0 - al) / a0;
        }

        double process (double x) noexcept
        {
            for (int s = 0; s < 2; ++s)
            {
                const double y = b0 * x + z1[s];
                z1[s] = b1 * x - a1 * y + z2[s];
                z2[s] = b2 * x - a2 * y;
                x = y;
            }
            return x;
        }
    };

    static constexpr double kEps = 1.0e-3;
    static constexpr double kRef = 0.05;  // enveloppe de référence : g = 1 quand la bande de porteuse vaut kRef
    static constexpr double kMaxFlatGain = 10.0;
    // le suiveur attaque / release surestime la moyenne de |x| d un bruit : -2,8 dB (±0,35) mesurés en sources
    // internes plates par rapport au mode guitare (bruit blanc), pour 8 à 32 bandes, largeur 0,5 à 2, aplatissement 0 à 100 %
    static constexpr double kInternalCal = 1.38;

    VocoderParams P;
    double sr = 48000.0;
    bool configured = false;
    int nBands = 16;
    double tLo = 100, tHi = 8000, tWidth = 1, tFormant = 0;   // cibles
    double sLo = 100, sHi = 8000, sWidth = 1, sFormant = 0;   // valeurs glissées
    double flatNow = 0.7, aGlide = 0.1;
    std::array<Biquad, kMaxBands> mod;
    std::array<std::array<Biquad, kMaxBands>, 2> car;
    std::array<double, kMaxBands> env {}, centre {}, tilt {};
    std::array<std::array<double, kMaxBands>, 2> envCar {}, gCur {}, gStep {};
    Biquad sib[2];
    double aAtt = 0, aRel = 0, aCar = 0, gain = 1, bandNorm = 1, makeup = 1;

    int ctl = 0;
    double aCarUp = 0;
    // sources internes, modulation des formants
    double pkWet = 0.0, pkCar = 0.0, aPk = 0.9999, aAgcFast = 0.0;
    double qBand = 4.0, fMod = 0.0, fApplied = 0.0, aCarFast = 0.0, msCar = 0.0, msCarFast = 0.0;
    std::array<double, kMaxBands> bandPow {}, shape {}, nTarget {};
    std::array<int, kMaxBands> nTimer {};
    int64_t rng = 0;
    int prevSource = 0;
    static constexpr int kEnbwN = 64;
    std::array<double, kEnbwN> enbwTab {};
    bool enbwReady = false;
    double vPhase = 0.0, vRndA = 0.0, vRndB = 0.0, vowelPos = 0.0;

    // Formants (Hz, dB, largeur Hz), voix d'homme, table de Csound : A E I O U
    static constexpr double kVowelF[5][5] = { { 600, 1040, 2250, 2450, 2750 }, { 400, 1620, 2400, 2800, 3100 },
                                              { 250, 1750, 2600, 3050, 3340 }, { 400, 750, 2400, 2600, 2900 },
                                              { 350, 600, 2400, 2675, 2950 } };
    static constexpr double kVowelA[5][5] = { { 0, -7, -9, -9, -20 }, { 0, -12, -9, -12, -18 }, { 0, -30, -16, -22, -28 },
                                              { 0, -11, -21, -20, -40 }, { 0, -20, -32, -28, -36 } };
    static constexpr double kVowelB[5][5] = { { 60, 70, 110, 120, 130 }, { 40, 80, 100, 120, 120 }, { 60, 90, 100, 120, 120 },
                                              { 40, 80, 100, 120, 120 }, { 40, 80, 100, 120, 120 } };
    double msMod = 0, msWet = 0, aMs = 0, aAgc = 0, agc = 1, agcLog = 0, agcStep = 0;
};

} // namespace rnd

#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic pop
#endif
