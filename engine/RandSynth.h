// RandSynth — 4 voix, suréchantillonnage x2 optionnel, décimation demi-bande, anti-continu, tanh.
// Traduction de synth_render() (reference/rand_ref.py) et de rsynth_engine.genexpr.
#pragma once

// Comparaisons flottantes exactes voulues : elles reproduisent le code gen~ (sign, compteurs, etc.).
#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wfloat-equal"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
#endif

#include "RandEngine.h"
#include "RandLfo.h"
#include "RandMod.h"

namespace rnd
{

// Options propres au portage VST (absentes du device M4L).
struct SynthOptions
{
    // true : comportement exact du device M4L (sert au test de référence).
    //   - Dirty/Clean : kb = c/50, ka = (c-50)/25, suréchantillonnage x2 dès c >= 75 ;
    //   - anti-continu à coefficient fixe 0,995 (~38 Hz à 48 kHz) ;
    //   - changement de taux immédiat (FIR non vidé).
    // false (défaut du plugin) :
    //   - Dirty/Clean : kb = c/50, ka = (c-50)/50 (correction complète à 100 %) ;
    //   - suréchantillonnage commandé par `oversample`, indépendant de Dirty/Clean ;
    //   - anti-continu calé sur la fréquence d'échantillonnage (dcHz) ;
    //   - changement de taux : fondu de sortie, FIR vidé, puis fondu d'entrée.
    bool compatM4L = false;
    bool oversample = false;
    double dcHz = 5.0;
};

class RandSynth
{
public:
    static constexpr int kVoices = 4;
    // retard de groupe du demi-bande : 23 échantillons à 2*SR = 11,5 à SR (arrondi)
    static constexpr int kOversampleLatency = 12;

    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        lfoG.prepare (sr);
        for (auto& l : lfoV)
            l.prepare (sr);
        modSmoothA = 1.0 - std::exp (-1.0 / (0.002 * sr));  // lissage 2 ms des cibles continues
        reset();
    }

    LfoParams& lfoParams() noexcept { return L; }
    ModParams& modParams() noexcept { return M; }

    // Reset du LFO global (bouton Reset, départ du transport) : nouvelle graine si Graine fixe.
    void resetLfo() noexcept
    {
        if (L.seedlock > 0.5)
            lfoG.reset (seedfrom (L.seed));
        else
            lfoG.reset (lfoG.seedState());
    }

    // Valeur du LFO pour l'affichage : global, ou voix 1 en mode par voix.
    // décalage des formants du vocodeur demandé par le LFO (demi-tons, à ajouter au potard)
    double vocFormantMod() const noexcept { return vocFormantSt; }
    // modulation de l'octave du suivi guitare demandée par le LFO, dans l'espace normalisé de la cible
    // (à ajouter à la position normalisée du potard Octave) ; trkOctModActive() : un slot vise cette cible
    double trkOctMod() const noexcept { return trkOctAcc; }
    bool trkOctModActive() const noexcept { return trkOctOn; }
    // formes tirées par les voix actives depuis le dernier appel (bit i = Shape i), pour les voyants de l'interface
    uint32_t takeShapeMask() noexcept { const uint32_t m = shapeSeen; shapeSeen = 0; return m; }
    int lfoDisplayShape() const noexcept { return M.perVoice ? lfoV[0].shape() : lfoG.shape(); }
    double lfoDisplayValue() const noexcept { return M.perVoice ? lfoV[0].value() : lfoG.value(); }
    double lfoVoiceValue (int v) const noexcept { return M.perVoice ? lfoV[v].value() : lfoG.value(); }

    SynthOptions& options() noexcept { return opt; }

    // Taux actuellement utilisé par le moteur (1 ou 2), pour le report de latence.
    int currentOversampling() const noexcept { return los; }

    // Remise à zéro complète (équivalent du chargement du device).
    void reset() noexcept
    {
        for (int v = 0; v < kVoices; ++v)
        {
            st[v].clear();
            vx[v] = VoiceCtl();
            vp[v] = 60.0; vg[v] = 0.0; vt[v] = 0.0; bend[v] = 0.0; lastPv[v] = 0.0;
            busy[v] = -1; age[v] = 0;
        }
        clock = 0;
        gr = seedfrom (P.seed);
        los = 1;
        for (auto& ch : fir)
            ch.fill (0.0);
        fpos = 0;
        dcxl = dcyl = dcxr = dcyr = 0.0;
        dcR = opt.compatM4L ? 0.995 : std::exp (-kTwoPi * opt.dcHz / sr);
        lfoG.reset (seedfrom (L.seed));
        lfoRng = seedfrom (L.seed + 104729.0);
        for (int v = 0; v < kVoices; ++v)
        {
            lfoV[v].reset (seedfrom (L.seed + 7919.0 * (v + 1)));
            ys[v] = 0.0;
            Pv[v] = P;
        }
        los = desiredOS();  // au chargement, on démarre directement au bon taux
        switchGain = 1.0;
        switchPhase = 0;
    }

    SynthParams& params() noexcept { return P; }
    const SynthParams& params() const noexcept { return P; }

    // ---- MIDI : modèle de l'objet Max [poly 4 1] (voix libre de plus petit numéro, sinon vol de la plus ancienne)
    // renvoie la voix utilisée (-1 pour un note-off)
    int noteOn (int pitch, int velocity) noexcept
    {
        if (velocity <= 0) { noteOff (pitch); return -1; }
        int v = -1;
        for (int q = 0; q < kVoices; ++q)
            if (busy[q] < 0) { v = q; break; }
        if (v < 0)
        {
            v = 0;
            for (int q = 1; q < kVoices; ++q)
                if (age[q] < age[v]) v = q;
        }
        age[v] = ++clock;
        busy[v] = pitch;
        vp[v] = (double) pitch;
        vg[v] = (double) velocity;
        vt[v] += 1.0;
        bend[v] = 0.0;
        return v;
    }

    // Décalage de hauteur continu d'une voix, en demi-tons (suivi de hauteur : bends, vibrato, glisse).
    // La graine par note reste calculée sur la note entière du note-on.
    void setBend (int v, double semis) noexcept
    {
        if (v >= 0 && v < kVoices) bend[v] = semis;
    }

    // hauteur (note MIDI fractionnaire) jouée par une voix au dernier échantillon, pour les tests et l'affichage
    double voicePitch (int v) const noexcept { return lastPv[v]; }

    void noteOff (int pitch) noexcept
    {
        for (int v = 0; v < kVoices; ++v)
            if (busy[v] == pitch) { busy[v] = -1; vg[v] = 0.0; break; }
    }

    // relâche une voix précise (suivi de hauteur : la nouvelle note est lancée avant de relâcher l'ancienne)
    void releaseVoice (int v) noexcept
    {
        if (v >= 0 && v < kVoices) { busy[v] = -1; vg[v] = 0.0; }
    }

    void allNotesOff() noexcept
    {
        for (int v = 0; v < kVoices; ++v) { busy[v] = -1; vg[v] = 0.0; }
    }

    // Un échantillon stéréo.
    void renderSample (double& outL, double& outR) noexcept
    {
        const bool mod = M.any();
        const bool volPerVoice = mod && M.targets (ModVol);
        double yG = 0.0;
        const bool vocF = M.targets (ModVocFormant);
        trkOctOn = M.targets (ModTrkOct);
        if (! M.perVoice || vocF || trkOctOn)
            yG = lfoG.step (L);  // le LFO global tourne en permanence (affichage, phase reproductible)
        if (vocF || trkOctOn)
        {
            // cibles hors synthé (formants du vocodeur, octave du suivi) : toujours suivies par le LFO global (lissé 2 ms)
            ysG += modSmoothA * (yG - ysG);
            double accF = 0.0, accO = 0.0;
            for (const auto& sl : M.slots)
                if (sl.depth != 0.0 && (sl.target == ModVocFormant || sl.target == ModTrkOct))
                    (sl.target == ModVocFormant ? accF : accO) += sl.offset * 0.01 + sl.depth * 0.01 * 0.5 * ysG - 0.5;
            vocFormantSt = 48.0 * accF;   // plage −24..24 demi-tons, linéaire
            trkOctAcc = accO;
        }
        else
        {
            vocFormantSt = 0.0;
            trkOctAcc = 0.0;
        }
        int OS = los;
        if (opt.compatM4L)
            OS = desiredOS();
        else
            OS = advanceSwitch();
        const double SRX = sr * OS;
        if (OS != los)
        {
            if (! opt.compatM4L)
                for (auto& ch : fir)
                    ch.fill (0.0);  // pas de vieux échantillons dans le décimateur
            // changement de taux : on remet les événements en cours à l'échelle
            const double rt = (double) OS / (double) los;
            for (auto& s : st)
            {
                s.cur.inc /= rt;
                s.old.inc /= rt;
                s.rem = std::floor (s.rem * rt);
                s.xl = std::floor (s.xl * rt);
                s.xp = std::floor (s.xp * rt);
            }
        }
        double mix[2][2] = { { 0.0, 0.0 }, { 0.0, 0.0 } };  // [sous-échantillon][canal]
        const int nd = (int) clampd (std::floor (P.dvoices + 0.5), 1, 4);
        const double ainc = 1.0 / maxd (1.0, P.atk * 0.001 * sr);
        const double rinc = 1.0 / maxd (1.0, P.rel * 0.001 * sr);

        for (int it = 0; it < 4 * OS; ++it)
        {
            const int vi = it % 4;
            const int sb = it / 4;
            double pv = vp[vi], gv = vg[vi], tv = vt[vi];
            if (P.drone > 0.5 && vi < nd)
            {
                const double cpos = nd > 1 ? ((double) vi / (double) (nd - 1) * 2.0 - 1.0) : 0.0;
                pv = P.dpitch + P.detune * 0.01 * cpos;
                gv = 100.0;
                tv = -1000.0;
            }
            VoiceCtl& c = vx[vi];
            bool noteOnNow = false;
            if (sb == 0 && tv != c.ltr)
            {
                noteOnNow = true;
                // note-on : graine par note (même note = même son si "Graine fixe")
                c.ltr = tv;
                if (gv > 0.0)
                    c.vel = gv / 127.0;
                c.pf = 0.0;
                if (P.seedlock > 0.5)
                    c.r = seedfrom (P.seed * 131.0 + std::floor (pv) + vi * 977.0 * (tv < -999.0 ? 1.0 : 0.0));
                else
                    c.r = (int64_t) std::floor (lcg (gr) * 2147483645.0) + 1;
                if (c.env < 0.001)
                    st[vi].clear();
                st[vi].rem = 0; st[vi].xl = 0; st[vi].xp = 0;
            }
            if (sb == 0)
                c.env = gv > 0.0 ? mind (1.0, c.env + ainc) : maxd (0.0, c.env - rinc);

            // ---- modulation : paramètres propres à la voix pour cet échantillon
            if (mod && sb == 0)
            {
                double y = yG;
                if (M.perVoice)
                {
                    if (noteOnNow)
                    {
                        // LFO par voix : remis à zéro au note-on (graine du LFO + numéro de voix si Graine fixe)
                        if (L.seedlock > 0.5)
                            lfoV[vi].reset (seedfrom (L.seed + 7919.0 * (vi + 1)));
                        else
                            lfoV[vi].reset ((int64_t) std::floor (lcg (lfoRng) * 2147483645.0) + 1);
                        ys[vi] = 0.0;
                    }
                    y = c.env > 0.0 ? lfoV[vi].step (L) : 0.0;
                }
                ys[vi] += modSmoothA * (y - ys[vi]);
                Pv[vi] = P;
                applyMod (Pv[vi], y, ys[vi]);
            }
            const SynthParams& Q = mod ? Pv[vi] : P;
            if (mod)
            {
                // hauteur modulée : le drone suit Hauteur/Désaccord modulés, les notes MIDI sont décalées d'autant
                if (P.drone > 0.5 && vi < nd)
                {
                    const double cpos = nd > 1 ? ((double) vi / (double) (nd - 1) * 2.0 - 1.0) : 0.0;
                    pv = Q.dpitch + Q.detune * 0.01 * cpos;
                }
                else
                    pv = vp[vi] + bend[vi] + (Q.dpitch - P.dpitch);
            }
            else if (! (P.drone > 0.5 && vi < nd))
                pv = vp[vi] + bend[vi];
            lastPv[vi] = pv;
            const double kb = clampd (Q.clean / 50.0, 0, 1);
            const double ka = clampd ((Q.clean - 50.0) / (opt.compatM4L ? 25.0 : 50.0), 0, 1);

            if (c.env > 0.0)
            {
                const double f0 = mtof (pv);
                if (sb == 0 && c.pf > 0.0 && c.pf != f0)
                {
                    // la hauteur suit en continu
                    const double kf = f0 / c.pf;
                    st[vi].cur.inc = mind (0.45, st[vi].cur.inc * kf);
                    st[vi].old.inc = mind (0.45, st[vi].old.inc * kf);
                }
                c.pf = f0;
                // garde-fou : état invalide (NaN) -> remise à zéro de la voix
                if (std::isnan (st[vi].cur.ph) || std::isnan (st[vi].cur.K) || std::isnan (st[vi].last) || std::isnan (st[vi].old.ph))
                    st[vi].clear();

                static constexpr double panPos[4] = { -1.0, 1.0, -0.33, 0.33 };
                const double pan = panPos[vi] * clampd (Q.width * 0.01, 0, 1);
                const double gl = std::sqrt (1.0 - pan), gR = std::sqrt (1.0 + pan);

                auto timing = [&] (int64_t& rr) -> TimingResult
                {
                    const double u1 = lcg (rr);
                    const double dlo = maxd (0.05, mind (Q.durlo, Q.durhi));
                    const double dhi = maxd (dlo, maxd (Q.durlo, Q.durhi));
                    double per = dlo * std::pow (dhi / dlo, u1);
                    if (Q.durdist > 0.5)
                    {
                        const double dm = std::sqrt (dlo * dhi);
                        per = clampd (-dm * std::log (1.0 - 0.999 * u1), dlo, dhi);
                    }
                    if (Q.intper > 0.5)
                        per = maxd (1.0, std::floor (per + 0.5));
                    const double nlen = maxd (1.0, std::floor (per * SRX / f0));
                    const double u3 = lcg (rr);
                    double ratio = std::pow (2.0, Q.spread * (2.0 * u3 - 1.0) / 12.0);
                    if (Q.harm > 0.5)
                        ratio = ratio >= 1.0 ? maxd (1.0, std::floor (ratio + 0.5))
                                             : 1.0 / maxd (1.0, std::floor (1.0 / ratio + 0.5));
                    return { nlen, mind (0.45, f0 * ratio / SRX) };
                };

                const double y = engineStep (st[vi], c.r, Q, timing, kb, ka, SRX);
                shapeSeen |= 1u << (unsigned) st[vi].cur.sh;
                double vsig = y * c.env * c.vel;
                if (volPerVoice)
                    vsig *= Q.vol * 0.02;  // Volume modulé : gain par voix avant la saturation
                if (std::isnan (vsig)) vsig = 0.0;
                mix[sb][0] += vsig * gl;
                mix[sb][1] += vsig * gR;
            }
            if (std::isnan (c.env)) c.env = 0.0;
        }

        if (switchGain < 1.0)  // fondu de bascule, appliqué avant le décimateur (pas d'échelon dans le FIR)
            for (auto& m : mix) { m[0] *= switchGain; m[1] *= switchGain; }

        // ---- décimation x2 ou sortie directe
        double ml = mix[0][0], mr = mix[0][1];
        if (OS > 1)
        {
            for (int sb = 0; sb < 2; ++sb)
            {
                fpos = (fpos + 1) & 63;
                fir[0][fpos] = mix[sb][0];
                fir[1][fpos] = mix[sb][1];
            }
            // seuls les coefficients non nuls (ordre croissant : même résultat que la somme complète)
            double fl = 0.0, fr = 0.0;
            for (int k : kHbNonZero)
            {
                const int ik = (fpos - k) & 63;
                fl += kHb[k] * fir[0][ik];
                fr += kHb[k] * fir[1][ik];
            }
            ml = fl; mr = fr;
        }
        if (std::isnan (ml)) ml = 0.0;
        if (std::isnan (mr)) mr = 0.0;
        // filtre anti-continu, protégé contre les NaN
        double ol = ml - dcxl + dcR * dcyl;
        double orr = mr - dcxr + dcR * dcyr;
        if (std::isnan (ol)) ol = 0.0;
        if (std::isnan (orr)) orr = 0.0;
        dcxl = ml; dcyl = ol; dcxr = mr; dcyr = orr;
        if (volPerVoice)
        {
            outL = std::tanh (ol);
            outR = std::tanh (orr);
        }
        else
        {
            outL = std::tanh (ol * P.vol * 0.02);  // ordre des opérations de la référence
            outR = std::tanh (orr * P.vol * 0.02);
        }
        los = OS;
    }

    // Lecture pour l'interface (non temps réel strict)
    double voiceEnvelope (int v) const noexcept { return vx[v].env; }
    bool voiceActive (int v) const noexcept { return vx[v].env > 0.0; }

private:
    static double* modField (SynthParams& Q, int t) noexcept
    {
        switch (t)
        {
            case ModPitch:  return &Q.dpitch;  case ModSpread: return &Q.spread;
            case ModDurLo:  return &Q.durlo;   case ModDurHi:  return &Q.durhi;
            case ModAmpLo:  return &Q.amplo;   case ModAmpHi:  return &Q.amphi;
            case ModWSin:   return &Q.wsin;    case ModWTri:   return &Q.wtri;
            case ModWSaw:   return &Q.wsaw;    case ModWRamp:  return &Q.wramp;
            case ModWSqr:   return &Q.wsqr;    case ModWSil:   return &Q.wsil;
            case ModPull:   return &Q.pull;    case ModSmoo:   return &Q.smoo;
            case ModVol:    return &Q.vol;     case ModWidth:  return &Q.width;
            case ModClean:  return &Q.clean;   case ModDetune: return &Q.detune;
            default:        return nullptr;
        }
    }

    // y : sortie brute du LFO (cibles lues à la création d'un événement) ; ysm : sortie lissée (cibles continues)
    void applyMod (SynthParams& Q, double y, double ysm) const noexcept
    {
        double acc[ModTargetCount] = {};
        bool has[ModTargetCount] = {};
        for (const auto& sl : M.slots)
        {
            if (sl.target <= ModNone || sl.target >= ModTargetCount || sl.depth == 0.0)
                continue;
            const double yy = modIsContinuous (sl.target) ? ysm : y;
            acc[sl.target] += sl.offset * 0.01 + sl.depth * 0.01 * 0.5 * yy - 0.5;
            has[sl.target] = true;
        }
        for (int t = 1; t < ModTargetCount; ++t)
            if (has[t])
            {
                double* f = modField (Q, t);
                if (f == nullptr) continue;   // cible hors synthé (formants du vocodeur)
                const ModRange rg = modRange (t);
                const double n = clampd (modToNorm (rg, *f) + acc[t], 0.0, 1.0);
                *f = modFromNorm (rg, n);
            }
    }

    int desiredOS() const noexcept
    {
        if (opt.compatM4L)
            return P.clean >= 75.0 ? 2 : 1;
        return opt.oversample ? 2 : 1;
    }

    // Changement de taux sans clic : fondu de sortie (5 ms), silence le temps de vider le décimateur,
    // bascule, puis fondu d'entrée (5 ms). Le gain s'applique avant le décimateur.
    int advanceSwitch() noexcept
    {
        const double step = 1.0 / maxd (1.0, 0.005 * sr);
        const int want = desiredOS();
        switch (switchPhase)
        {
            case 0:
                if (want == los)
                    return los;
                switchPhase = 1;
                [[fallthrough]];
            case 1:  // descente
                switchGain -= step;
                if (switchGain <= 0.0)
                {
                    switchGain = 0.0;
                    switchPhase = 2;
                    holdCount = 0;
                }
                return los;
            case 2:  // silence : le FIR se vide de ce qui reste (47 coefficients à 2*SR = 24 échantillons)
                if (++holdCount < 25)
                    return los;
                switchPhase = 3;
                return want;  // bascule pendant le silence
            default:  // 3 : remontée
                switchGain += step;
                if (switchGain >= 1.0)
                {
                    switchGain = 1.0;
                    switchPhase = 0;
                }
                return los;
        }
    }

    struct VoiceCtl
    {
        double env = 0.0, ltr = 0.0, vel = 0.0, pf = 0.0;
        int64_t r = 0;
    };

    static constexpr double kHb[47] = {
        -0.0001977008, 0.0, 0.0005764334, 0.0, -0.0013514572, 0.0, 0.0027283621, 0.0,
        -0.0049870509, 0.0, 0.0084982427, 0.0, -0.0137870949, 0.0, 0.0217118427, 0.0,
        -0.0339787322, 0.0, 0.0549439078, 0.0, -0.1006567014, 0.0, 0.3164571530, 0.5,
         0.3164571530, 0.0, -0.1006567014, 0.0, 0.0549439078, 0.0, -0.0339787322, 0.0,
         0.0217118427, 0.0, -0.0137870949, 0.0, 0.0084982427, 0.0, -0.0049870509, 0.0,
         0.0027283621, 0.0, -0.0013514572, 0.0, 0.0005764334, 0.0, -0.0001977008 };
    static constexpr int kHbNonZero[25] = { 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 23,
                                            24, 26, 28, 30, 32, 34, 36, 38, 40, 42, 44, 46 };

    SynthParams P;
    SynthOptions opt;
    LfoParams L;
    ModParams M;
    RandLfo lfoG, lfoV[kVoices];
    int64_t lfoRng = 1;
    double ys[kVoices] {};
    SynthParams Pv[kVoices];
    double modSmoothA = 0.0, ysG = 0.0, vocFormantSt = 0.0, trkOctAcc = 0.0;
    bool trkOctOn = false;
    uint32_t shapeSeen = 0;
    double sr = 48000.0;
    double dcR = 0.995;
    double switchGain = 1.0;
    int switchPhase = 0, holdCount = 0;
    VoiceState st[kVoices];
    VoiceCtl vx[kVoices];
    double vp[kVoices] {}, vg[kVoices] {}, vt[kVoices] {}, bend[kVoices] {}, lastPv[kVoices] {};
    int busy[kVoices] {};
    int64_t age[kVoices] {};
    int64_t clock = 0;
    int64_t gr = 1;
    int los = 1;
    std::array<std::array<double, 64>, 2> fir {};
    int fpos = 0;
    double dcxl = 0, dcyl = 0, dcxr = 0, dcyr = 0;
};

} // namespace rnd

#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic pop
#endif
