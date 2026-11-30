// Suivi de hauteur monophonique pour guitare (C++ pur, sans JUCE).
//
// Chaîne : passe-bas 4e ordre (2,2 kHz, sert aussi d'anti-repliement) -> décimation vers ~16 kHz -> YIN.
//  - Plage : 65 Hz (ré grave en Drop D, avec marge) à 1,45 kHz (au-delà du mi aigu à la 24e case).
//  - Après une attaque, YIN n'utilise que les échantillons postérieurs à l'attaque, avec une fenêtre qui grandit :
//    une note est acceptée dès que deux périodes ont été vues et que l'octave inférieure a pu être examinée
//    (≈ 9 ms pour un mi 4, ≈ 28 ms pour le mi grave). C'est l'estimation rapide ; elle est ensuite affinée
//    toutes les 2 ms sur une fenêtre complète.
//  - Attaques : énergie au-dessus de 1 kHz (enveloppe rapide / lente), plus énergie large bande, période réfractaire.
//  - Erreurs d'octave : un saut d'octave (ou de douzième) sans attaque doit persister 30 ms avant d'être accepté.
//  - Fin de note : niveau sous la porte - 6 dB pendant 40 ms, ou hauteur introuvable pendant 150 ms.
//  - Legato : un changement rapide (< 15 ms) et stable de plus de 0,7 demi-ton rejoue une note ; un glissement lent
//    (bend, vibrato) reste un glissement de hauteur.
#pragma once

#include <array>
#include <cmath>
#include <vector>

#include "RandOnset.h"

#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wfloat-equal"
#endif

namespace rnd
{

struct TrackerParams
{
    double gateDb = -45.0;     // Sensibilité : seuil d'entrée (dBFS)
    double confidence = 60.0;  // % : 100 = très strict (seuil YIN 0,05), 0 = permissif (0,30)
    bool legatoRetrigger = true;
};

struct TrackEvent
{
    enum Type { None = 0, NoteOn, NoteOff } type = None;
    double pitch = 0.0;  // note MIDI fractionnaire
    int velocity = 0;
};

class RandTracker
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        D = std::max (1, (int) std::lround (sr / 16000.0));
        fsd = sr / D;
        maxLag = (int) std::ceil (fsd / kFmin);
        minLag = std::max (2, (int) std::floor (fsd / kFmax));
        ring.assign ((size_t) kRing, 0.0);
        d.assign ((size_t) maxLag + 2, 0.0);
        dn.assign ((size_t) maxLag + 2, 1.0);
        setLowpass (lp[0], 2200.0, 0.5412, sr);
        setLowpass (lp[1], 2200.0, 1.3066, sr);
        onsetDet.prepare (sr);
        reset();
    }

    void reset()
    {
        for (auto& f : lp) f.clear();
        onsetDet.reset();
        std::fill (ring.begin(), ring.end(), 0.0);
        wpos = 0; dcount = 0; sinceOnset = 1 << 30; sinceOnsetD = 1 << 30;
        lvl = 0.0;
        state = Idle; pitchNow = 0.0; conf = 0.0;
        lowCount = 0; lostCount = 0; octaveCount = 0; peakLvl = 0;
        hist.fill (0.0); histN = 0; noteBase = 0.0; stableSince = 0; legatoCount = 0;
        hopCount = 0;
    }

    void setParams (const TrackerParams& p) noexcept { P = p; }

    // Un échantillon d'entrée ; renvoie un événement éventuel (au plus un par échantillon).
    TrackEvent push (double x) noexcept
    {
        TrackEvent ev;
        if (! std::isfinite (x)) x = 0.0;

        // ---- enveloppes plein débit (porte, attaques, vélocité) : détecteur d'attaques partagé (RandOnset.h)
        const double gate = std::pow (10.0, P.gateDb / 20.0);
        const bool onset = onsetDet.push (x, gate);
        lvl = onsetDet.level();
        if (sinceOnset < (1 << 30)) ++sinceOnset;

        if (onset)
        {
            sinceOnset = 0; sinceOnsetD = 0;
            peakLvl = 0;
            if (state == Active || state == Pending)
                retriggerPending = true;
            pendingEst = 0.0;
            state = state == Idle ? Pending : state;
            if (state == Active) state = Pending;
        }
        if (sinceOnset < (int) (0.015 * sr))
            peakLvl = std::max (peakLvl, lvl);

        // ---- fin de note par le niveau
        if (state == Active)
        {
            notePeak = std::max (notePeak, lvl);
            lowCount = lvl < gate * 0.5 ? lowCount + 1 : 0;
            if (lowCount > (int) (0.040 * sr))
            {
                state = Idle;
                ev.type = TrackEvent::NoteOff;
                return ev;
            }
        }

        // ---- décimation
        double y = lp[1].process (lp[0].process (x));
        if (++dcount < D)
            return ev;
        dcount = 0;
        ring[(size_t) wpos] = y;
        wpos = (wpos + 1) & (kRing - 1);
        if (sinceOnsetD < (1 << 30)) ++sinceOnsetD;
        if (++hopCount < kHop)
            return ev;
        hopCount = 0;

        // ---- analyse YIN (toutes les 2 ms)
        if (state == Idle && lvl < gate)
            return ev;
        const int cap = (5 * maxLag) / 2;  // assez pour W = lagMax = maxLag (ré grave : W >= une période)
        int avail = state == Pending ? sinceOnsetD : (sinceOnsetD < cap ? sinceOnsetD : cap);
        if (state == Active && pitchNow > 0.0)
        {
            // fenêtre calée sur la note jouée : ~1,5 période d'intégration + 2,5 périodes de retard (octave inférieure)
            const double tauNow = fsd / (440.0 * std::pow (2.0, (pitchNow - 69.0) / 12.0));
            avail = std::min (avail, (int) std::ceil (4.2 * tauNow) + 8);
        }
        double tau = 0.0;
        const double prefer = (state == Active && pitchNow > 0.0) ? fsd / (440.0 * std::pow (2.0, (pitchNow - 69.0) / 12.0)) : 0.0;
        const bool found = yin (std::min (avail, cap), tau, prefer);
        const double est = found ? 69.0 + 12.0 * std::log2 (fsd / tau / 440.0) : 0.0;
        dbgFound = found; dbgEst = est; dbgAvail = avail;

        if (state == Pending)
        {
            if (found)
            {
                // deux estimations concordantes (à 0,5 demi-ton) avant le note-on : le transitoire d'attaque
                // donne parfois une première estimation fausse
                if (pendingEst > 0.0 && std::fabs (est - pendingEst) < 0.5)
                {
                    pendingEst = 0.0;
                    acceptNote (est, ev);
                    return ev;
                }
                pendingEst = est;
            }
            else
                pendingEst = 0.0;
            if (sinceOnset > (int) (0.080 * sr))  // pas de hauteur fiable (accord étouffé, bruit) : abandon
            {
                const bool wasRetrig = retriggerPending;
                retriggerPending = false;
                state = wasRetrig ? Active : Idle;
                if (wasRetrig) { lostCount = 0; }
            }
            return ev;
        }

        if (state == Idle)
        {
            // note sans attaque nette (attaque douce, fondu) : hauteur stable 40 ms au-dessus de la porte
            if (found && lvl > gate)
            {
                pushHist (est);
                if (histN >= 20 && histSpread() < 0.3)
                    acceptNote (median3(), ev);
            }
            else
                histN = 0;
            return ev;
        }

        // ---- état Active : suivi continu
        if (! found)
        {
            if (++lostCount > (int) (0.150 * fsd / kHop))
            {
                state = Idle;
                ev.type = TrackEvent::NoteOff;
            }
            return ev;
        }
        lostCount = 0;
        double p = est;
        // saut d'octave / de douzième sans attaque : doit persister 30 ms
        const double jump = p - pitchNow;
        const double aj = std::fabs (jump);
        const bool octaveLike = std::fabs (aj - 12.0) < 0.6 || std::fabs (aj - 19.02) < 0.6 || std::fabs (aj - 24.0) < 0.6
                                || (lvl < 0.25 * notePeak && (std::fabs (aj - 7.02) < 0.4 || std::fabs (aj - 4.98) < 0.4));
        if (octaveLike)
        {
            if (++octaveCount < (int) (0.030 * fsd / kHop))
                return ev;
        }
        octaveCount = 0;
        pushHist (p);
        p = median3();
        // legato : saut rapide et stable de plus de 0,7 demi-ton -> nouvelle note
        if (P.legatoRetrigger && std::fabs (p - noteBase) > 0.7)
        {
            const double prev = histAt (6);  // ~12 ms plus tôt
            if (std::fabs (p - prev) > 0.5 && histSpreadLast (3) < 0.2)
            {
                if (++legatoCount >= 2)
                {
                    legatoCount = 0;
                    noteBase = std::round (p);
                    pitchNow = p;
                    ev.type = TrackEvent::NoteOn;
                    ev.pitch = p;
                    ev.velocity = lastVelocity;
                    return ev;
                }
            }
            else
                legatoCount = 0;
        }
        pitchNow = p;
        return ev;
    }

    bool active() const noexcept { return state == Active; }
    double pitch() const noexcept { return pitchNow; }        // note MIDI fractionnaire (dernière estimation)
    double confidenceValue() const noexcept { return conf; }  // 0..1
    double level() const noexcept { return lvl; }
    int decimation() const noexcept { return D; }
    // diagnostic (tests) : dernière analyse
    bool dbgFound = false; double dbgEst = 0; int dbgAvail = 0;
    int stateValue() const noexcept { return (int) state; }

private:
    enum State { Idle, Pending, Active };

    struct Biquad
    {
        double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void clear() { z1 = z2 = 0; }
        double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    static void setLowpass (Biquad& f, double fc, double q, double fs)
    {
        const double w = 2 * 3.141592653589793 * fc / fs, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al;
        f.b0 = (1 - c) * 0.5 / a0; f.b1 = (1 - c) / a0; f.b2 = f.b0; f.a1 = -2 * c / a0; f.a2 = (1 - al) / a0;
    }

    double sampleAgo (int k) const noexcept { return ring[(size_t) ((wpos - 1 - k) & (kRing - 1))]; }

    // YIN sur les `avail` derniers échantillons décimés. Renvoie la période (en échantillons décimés, fractionnaire).
    // `prefer` : période de la note en cours (0 = aucune) ; si elle reste nettement périodique, elle l'emporte
    // sur un sous-multiple (évite de sauter sur une harmonique pendant une note tenue).
    bool yin (int avail, double& tauOut, double prefer = 0.0) noexcept
    {
        // fenêtre d'intégration W et retard maximal : grandissent avec les données disponibles après l'attaque
        // 60 % des données pour les retards (octave inférieure examinable), le reste pour l'intégration
        const int lagMax = std::min (maxLag, (int) (avail * 0.6));
        const int W = std::min (maxLag, std::max (32, avail - lagMax));
        if (lagMax < minLag + 2)
            return false;
        // différence d(τ) = Σ (x_j - x_{j+τ})², sur les W échantillons les plus anciens de la fenêtre
        const int base = W + lagMax - 1;  // indice (en "échantillons passés") du plus ancien
        double run = 0.0;
        dn[0] = 1.0;
        for (int t = 1; t <= lagMax; ++t)
        {
            double s = 0.0;
            for (int j = 0; j < W; ++j)
            {
                const double df = sampleAgo (base - j) - sampleAgo (base - j - t);
                s += df * df;
            }
            d[(size_t) t] = s;
            run += s;
            dn[(size_t) t] = run > 0 ? s * t / run : 1.0;
        }
        const double thr = 0.30 - 0.25 * std::fmin (1.0, std::fmax (0.0, P.confidence * 0.01));
        int t = minLag;
        int best = -1;
        for (; t <= lagMax; ++t)
            if (dn[(size_t) t] < thr)
            {
                while (t + 1 <= lagMax && dn[(size_t) t + 1] < dn[(size_t) t]) ++t;
                best = t;
                break;
            }
        auto minNear = [&] (double centre, double tol, int& at)
        {
            const int a = std::max (minLag, (int) std::floor (centre * (1.0 - tol)));
            const int b = std::min (lagMax, (int) std::ceil (centre * (1.0 + tol)));
            double m = 1e9;
            at = -1;
            for (int k = a; k <= b; ++k)
                if (dn[(size_t) k] < m) { m = dn[(size_t) k]; at = k; }
            return m;
        };
        // continuité : pendant une note, la période courante l'emporte sur un sous-multiple si elle reste périodique
        // (seulement contre une harmonique de la note courante : période / 2, / 3 ou / 4 ; un vrai changement
        //  de note doit pouvoir passer)
        if (prefer > 0.0 && prefer <= lagMax && best > 0)
        {
            // rapports harmoniques vers le haut : x2, x3, x4, x3/2, x4/3. Sans risque pour un vrai legato à la quinte :
            // la règle ne joue que si l'ancienne période reste nettement périodique, ce qui cesse après un changement de note.
            bool harmonic = false;
            for (double k : { 2.0, 3.0, 4.0, 1.5, 4.0 / 3.0 })
                harmonic = harmonic || std::fabs (best * k / prefer - 1.0) < 0.03;
            int at = -1;
            const double m = minNear (prefer, 0.06, at);
            if (harmonic && at > 0 && m < 2.0 * thr)
                best = at;
        }
        if (best < 0)
        {
            conf = 0.0;
            return false;
        }
        // octave supérieure : si la demi-période est presque aussi périodique, on la préfère
        // (au début d'une note, l'attaque bruitée fait parfois accepter d'abord la période double)
        if (prefer <= 0.0 && best / 2 >= minLag)
        {
            int at = -1;
            const double m = minNear (best * 0.5, 0.04, at);
            if (at > 0 && m < thr * 1.6 && m < dn[(size_t) best] + 0.05)  // presque aussi périodique que la période trouvée
                best = at;
        }
        // il faut avoir vu deux périodes, et avoir pu examiner l'octave inférieure (si elle est dans la plage)
        if (best > W || lagMax < std::min (2 * best, maxLag))
            return false;
        conf = 1.0 - dn[(size_t) best];
        // interpolation parabolique
        double tau = best;
        if (best > 1 && best < lagMax)
        {
            const double y0 = dn[(size_t) best - 1], y1 = dn[(size_t) best], y2 = dn[(size_t) best + 1];
            const double den = y0 - 2 * y1 + y2;
            if (std::fabs (den) > 1e-12)
                tau += 0.5 * (y0 - y2) / den;
        }
        tauOut = tau;
        return true;
    }

    void acceptNote (double est, TrackEvent& ev) noexcept
    {
        const double gate = std::pow (10.0, P.gateDb / 20.0);
        const double pk = std::max (peakLvl, lvl);
        const double db = 20 * std::log10 (pk + 1e-12);
        const double g = 20 * std::log10 (gate);
        lastVelocity = (int) std::lround (std::fmin (127.0, std::fmax (1.0, 1.0 + 126.0 * (db - g) / (-6.0 - g))));
        state = Active;
        notePeak = pk;
        retriggerPending = false;
        pitchNow = est;
        noteBase = std::round (est);
        histN = 0;
        pushHist (est);
        lostCount = 0; lowCount = 0; octaveCount = 0; legatoCount = 0;
        ev.type = TrackEvent::NoteOn;
        ev.pitch = est;
        ev.velocity = lastVelocity;
    }

    void pushHist (double p) noexcept
    {
        for (size_t i = hist.size() - 1; i > 0; --i) hist[i] = hist[i - 1];
        hist[0] = p;
        histN = std::min ((int) hist.size(), histN + 1);
    }
    double histAt (int k) const noexcept { return hist[(size_t) std::min (k, std::max (0, histN - 1))]; }
    double median3() const noexcept
    {
        if (histN < 3) return hist[0];
        double a = hist[0], b = hist[1], c = hist[2];
        return std::max (std::min (a, b), std::min (std::max (a, b), c));
    }
    double histSpread() const noexcept { return histSpreadLast (histN); }
    double histSpreadLast (int n) const noexcept
    {
        n = std::min (n, histN);
        if (n <= 0) return 1e9;
        double lo = hist[0], hi = hist[0];
        for (int i = 1; i < n; ++i) { lo = std::min (lo, hist[(size_t) i]); hi = std::max (hi, hist[(size_t) i]); }
        return hi - lo;
    }

    static constexpr double kFmin = 65.0, kFmax = 1450.0;
    static constexpr int kRing = 2048, kHop = 32;

    TrackerParams P;
    double sr = 48000.0, fsd = 16000.0;
    int D = 3, maxLag = 246, minLag = 11;
    std::vector<double> ring, d, dn;
    int wpos = 0, dcount = 0, hopCount = 0;
    Biquad lp[2];
    OnsetDetector onsetDet;
    double lvl = 0, peakLvl = 0;
    State state = Idle;
    bool retriggerPending = false;
    int sinceOnset = 1 << 30, sinceOnsetD = 1 << 30, lowCount = 0, lostCount = 0, octaveCount = 0;
    int legatoCount = 0, stableSince = 0, lastVelocity = 100;
    double pitchNow = 0.0, conf = 0.0, noteBase = 0.0, pendingEst = 0.0, notePeak = 0.0;
    std::array<double, 24> hist {};
    int histN = 0;
};

} // namespace rnd

#if defined(__GNUC__) || defined(__clang__)
 #pragma GCC diagnostic pop
#endif
