#pragma once
// Détection rapide à hypothèses discrètes, ancrée sur l'attaque (v0.2, section 3.1).
//
// On n'a pas besoin de la hauteur exacte pour décider : il suffit de savoir laquelle des notes tempérées
// de la tessiture est jouée (précision d'un demi-ton, ~6 % de période).
//
//  - Fenêtre qui grandit depuis l'attaque : seuls les échantillons postérieurs à t0 + 1,5 ms sont utilisés
//    (on saute le bruit du médiator) ; pas de cadre fixe, rien à « vider ».
//  - Corrélation normalisée (NSDF) r(τ) = 2·Σ x[j]·x[j+τ] / Σ (x[j]² + x[j+τ]²), sur tout ce qui est
//    disponible depuis t0. Les sommes sont accumulées échantillon par échantillon pour chaque retard utile
//    (O(nombre de retards) par échantillon, uniquement entre l'attaque et la décision) : une évaluation ne
//    coûte qu'une division par retard, on peut évaluer toutes les 0,5 ms.
//  - Score d'une note = max de r sur ±3 % autour de sa période (désaccord, mise en vibration de la corde).
//    Un retard n'est évaluable qu'avec au moins 1,5 période de signal : les graves décident plus tard.
//
// Règle de décision (seuils mesurés sur les scénarios du harnais, voir tests/REPORT.md) :
//  - score ≥ 0,88 (0,85 dans les instructions : une décision fausse à 0,851 en recouvrement, scénario E ;
//    la plus basse des 240 décisions justes mesurées était à 0,881) ;
//  - marge ≥ 0,08 sur les voisins à ±1 et ±2 demi-tons. Écart aux instructions : les voisins sont évalués à
//    ±1 / ±2 demi-tons de la période MESURÉE (interpolée), et non sur leur propre fenêtre ±3 %. Avec les
//    fenêtres ±3 %, la fenêtre du voisin commence à 2,9 % de la vraie période ; une corde désaccordée de 20 c
//    (ou la surtension de l'attaque) ramène ce bord à 1,7 %, où r vaut encore ~0,95 : la marge tombait à 0,04
//    et la décision n'était jamais prise. La marge mesure ici ce qu'on veut savoir : à quel point la période
//    trouvée est meilleure qu'un demi-ton à côté ;
//  - octave : parmi les notes dont le score est à moins de 0,03 du meilleur, on prend la plus aiguë (sinon
//    l'octave inférieure, dont la période double est toujours aussi corrélée, gagnerait souvent). Puis, si
//    l'octave inférieure est dans la tessiture et évaluable, on la préfère si r(2T) dépasse r(T) de 0,03
//    (fondamentale réelle à 2T avec des harmoniques impairs faibles). Si elle n'est pas encore évaluable,
//    on attend au plus octaveWaitPeriods période(s) ;
//  - stable sur 2 évaluations consécutives (0,25 ms d'écart), 1 seule si la marge dépasse 0,15 (section 3.8).
//  - au moins 1,5 ms de fenêtre de corrélation, et un creux de r avant le pic (voir evaluate).
//  - Raccourci : si la note gagnante et ses voisins à ±1 et ±2 demi-tons ont le même décalage (0 c le plus
//    souvent), une erreur d'un demi-ton ne changerait rien au son : marge ≥ 0,04, 1 évaluation, mais score
//    ≥ 0,90. Le raccourci ne protège que des erreurs d'un ou deux demi-tons, pas d'une note lointaine encore
//    impossible à évaluer : avec 0,75, un Sol5 était décidé 3,5 ms après l'attaque d'un Mi3 ; à 0,85, un
//    Si4 sur un Mi4 (quinte : r = 0,86). Mesuré sur 231 décisions justes : 1 % sous 0,90, 5 % sous 0,98 ;
//    les 4 décisions fausses par raccourci étaient toutes entre 0,85 et 0,87.
//
// Header-only, sans JUCE, aucune allocation après prepare().
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>
#ifdef MAKAM_DEBUG_DECIDER
#include <cstdio>
#endif

namespace makam {

class FastNoteDecider
{
public:
    struct Params
    {
        float minScore = 0.88f, minMargin = 0.08f, fastMargin = 0.15f;
        float shortcutScore = 0.90f, shortcutMargin = 0.04f;
        float octavePrefer = 0.03f;      // r(2T) − r(T) au-delà duquel on prend l'octave inférieure
        float octaveWaitPeriods = 1.f;   // attente max si l'octave inférieure n'est pas encore évaluable
        float skipMs = 1.5f;             // bruit du médiator ignoré après t0
        float evalMs = 0.25f;            // intervalle entre évaluations (coût : une division par retard)
        float timeoutMs = 60.f;          // au-delà : on laisse la main à YIN
        float window = 0.03f;            // ±3 % autour de la période nominale
        float minDip = 0.25f;            // r doit retomber d'au moins ça entre 0,35 T et 0,65 T
        float minWindowMs = 1.5f;        // fenêtre de corrélation minimale
    };

    struct Decision
    {
        int note = -1;
        double period = 0.0;   // en échantillons à la fréquence d'origine
        float score = 0.f, margin = 0.f;
        bool shortcut = false, octaveChecked = false;
    };

    enum class Status { Idle, Waiting, Decided, Timeout };

    // lowest/highestMidi : bornes absolues possibles (dimensionnent les tableaux)
    void prepare (double sampleRate, int lowestMidi = 33, int highestMidi = 100)
    {
        fs = sampleRate;
        dec = fs > 60000.0 ? 2 : 1;          // 88,2 / 96 kHz -> 44,1 / 48 kHz : même coût qu'en 48 kHz
        fsd = fs / dec;
        designLowpass (5000.0);              // 4e ordre : anti-repliement à 96 kHz et atténuation du médiator
        const double fLow = 415.0 * std::pow (2.0, (lowestMidi - 69) / 12.0);
        tauMaxAbs = (int) std::ceil (fsd / fLow * 1.13 * 1.06) + 4;   // voisin à -2 demi-tons, +3 %, marge
        xy.assign ((size_t) tauMaxAbs + 2, 0.0);
        ee.assign ((size_t) tauMaxAbs + 2, 0.0);
        r.assign ((size_t) tauMaxAbs + 2, 0.f);
        int n = 1; while (n < (int) (0.25 * fsd) + 4 * tauMaxAbs) n <<= 1;
        hist.assign ((size_t) n, 0.f); hmask = n - 1;
        maxCand = highestMidi - lowestMidi + 1;
        candT.assign ((size_t) maxCand + 1, 0.0);
        candNote.assign ((size_t) maxCand + 1, 0);
        lowAbs = lowestMidi; highAbs = highestMidi;
        reset();
        setRange (40, 88, 440.f);
    }

    void reset()
    {
        for (auto& b : lp) b.z1 = b.z2 = 0.f;
        std::fill (hist.begin(), hist.end(), 0.f);
        m = -1; fullCount = 0; active = false; status = Status::Idle;
    }

    void setParams (const Params& p) noexcept { pr = p; }
    const Params& params() const noexcept { return pr; }

    void setRange (int lowMidi, int highMidi, float aRefHz) noexcept
    {
        lowMidi = std::max (lowMidi, lowAbs); highMidi = std::min (highMidi, highAbs);
        if (highMidi < lowMidi) highMidi = lowMidi;
        if (lowMidi == rangeLow && highMidi == rangeHigh && std::abs (aRefHz - aref) < 1e-3f) return;
        rangeLow = lowMidi; rangeHigh = highMidi; aref = aRefHz;
        nCand = 0;
        for (int note = highMidi; note >= lowMidi; --note)   // du plus aigu au plus grave : périodes croissantes
        {
            candNote[(size_t) nCand] = note;
            candT[(size_t) nCand] = fsd / (aref * std::pow (2.0, (note - 69) / 12.0));
            ++nCand;
        }
        // retards utiles : fenêtre ±3 % des notes extrêmes, voisins à ±2 demi-tons ; 2T des notes dont
        // l'octave inférieure est dans la tessiture ne dépasse jamais la période de la note la plus grave
        // (jusqu'à T/2 de la note la plus aiguë : test du creux, voir evaluate)
        tauLo = std::max (2, (int) std::floor (candT[0] * 0.35) - 1);
        tauHi = std::min (tauMaxAbs, (int) std::ceil (candT[(size_t) nCand - 1] * 1.1225 * (1.0 + pr.window)) + 2);
    }

    void setCents (const std::array<float, 12>& centsPerPc) noexcept { cents = centsPerPc; }
    void setGate (float lin) noexcept { gate2 = lin * lin; }

    // Un échantillon à la fréquence d'origine. Accumule si une analyse est en cours.
    void push (float x) noexcept
    {
        float v = x;
        for (auto& b : lp) v = b.tick (v);
        if (++fullCount % dec != 0) return;
        ++m;
        hist[(size_t) (m & hmask)] = v;
        if (active && m >= s) accumulate (m);
    }

    // Démarre une analyse ancrée sur t0 (index à la fréquence d'origine, compté depuis le premier push).
    void start (int64_t t0Full) noexcept
    {
        const int64_t skip = (int64_t) std::lround (pr.skipMs * 0.001 * fs);
        s = (t0Full + skip + dec - 1) / dec;
        if (s < m - (int64_t) hist.size() / 2) s = m - (int64_t) hist.size() / 2;
        for (int t = tauLo; t <= tauHi; ++t) { xy[(size_t) t] = 0.0; ee[(size_t) t] = 0.0; }
        energy = 0.0;
        active = true; status = Status::Waiting;
        lastNote = -1; stableCount = 0; firstOkA = -1;
        nextEval = s + std::max<int64_t> (1, (int64_t) std::lround (pr.evalMs * 0.001 * fsd));
        for (int64_t k = s; k <= m; ++k) accumulate (k);   // rattrapage (l'attaque est datée après coup)
    }

    void stop() noexcept { active = false; status = Status::Idle; }
    bool isActive() const noexcept { return active; }
    Status currentStatus() const noexcept { return status; }

    // signal disponible depuis le début de l'analyse, en ms
    double availableMs() const noexcept { return active ? (double) (m - s + 1) / fsd * 1000.0 : 0.0; }

    // À appeler après chaque push ; évalue toutes les evalMs.
    Status evaluate (Decision& out) noexcept
    {
        if (! active || m < nextEval) return status;
        nextEval = m + std::max<int64_t> (1, (int64_t) std::lround (pr.evalMs * 0.001 * fsd));
        const double A = (double) (m - s + 1);
        if (A / fsd * 1000.0 > pr.timeoutMs) { active = false; status = Status::Timeout; return status; }
        if (energy < gate2 * A) { stableCount = 0; return status; }

        // retard évaluable : au moins 1,5 période ET au moins minWindowMs de fenêtre de corrélation.
        // Sans ce plancher, une note aiguë n'a que 0,5 période de fenêtre (0,6 ms pour un Fa#5) : r = 0,98
        // sur 31 échantillons au début d'un Fa3, dont la forme d'onde est encore lisse (scénario A, 48 kHz).
        const double wmin = pr.minWindowMs * 0.001 * fsd;
        const double tauE = std::min (A / 1.5, A - wmin), tauN = std::min (A / 1.25, A - 0.5 * wmin);
        if (candT[0] * (1.0 + pr.window) > tauE) return status;   // même la note la plus aiguë n'est pas évaluable
        const int top = std::min (tauHi, (int) std::floor (tauN) + 1);
        for (int t = tauLo; t <= top; ++t) r[(size_t) t] = rAt (t);

        // score par note évaluable
        float best = -2.f;
        int nEval = 0;
        float scores[160];
        for (int c = 0; c < nCand && c < 160; ++c)
        {
            const double T = candT[(size_t) c];
            if (T * (1.0 + pr.window) > tauE) break;
            const int a = std::max (tauLo, (int) std::floor (T * (1.0 - pr.window)));
            const int b = std::min (top, (int) std::ceil (T * (1.0 + pr.window)));
            float sc = -2.f;
            for (int t = a; t <= b; ++t) sc = std::max (sc, r[(size_t) t]);
            scores[c] = sc; best = std::max (best, sc); ++nEval;
        }
        if (nEval == 0) return status;
        int win = -1;
        for (int c = 0; c < nEval; ++c) if (scores[c] >= best - 0.03f) { win = c; break; }   // le plus aigu des quasi-meilleurs

        // période fine : maximum dans la fenêtre, interpolation parabolique
        double Th; float rh;
        refine (candT[(size_t) win], pr.window, top, Th, rh);
        int note = nearestNote (Th);
        // Creux : un vrai pic de période T suppose que r est d'abord retombé (vers T/2, r ≈ (pairs − impairs)
        // / total, négatif pour une corde). Une forme d'onde lisse (note grave vue sur 2 ms seulement) corrèle
        // à tous les petits retards sans creux : sans ce test, le raccourci décidait un Sol5 sur un Mi2 3,6 ms
        // après l'attaque (scénario A, 44,1 kHz).
        {
            float dip = 2.f;
            const int a = std::max (tauLo, (int) std::floor (0.35 * Th)), b = std::min (top, (int) std::ceil (0.65 * Th));
            for (int t = a; t <= b; ++t) dip = std::min (dip, r[(size_t) t]);
#ifdef MAKAM_DEBUG_DECIDER
            dbgDip = dip;
#endif
            if (dip > rh - pr.minDip) { stableCount = 0; lastNote = -1; return status; }
        }
        bool octaveChecked = false;
        if (note - 12 >= rangeLow)
        {
            const double T2 = 2.0 * Th;
            if (T2 * 1.015 + 1.0 <= tauE)
            {
                octaveChecked = true;
                double T2h; float r2;
                refine (T2, 0.015, top, T2h, r2);
                if (r2 > rh + pr.octavePrefer) { Th = T2h; rh = r2; note = nearestNote (Th); }
            }
            else if (pr.octaveWaitPeriods > 0.f)
            {
                if (firstOkA < 0) firstOkA = A;
                if (A < firstOkA + pr.octaveWaitPeriods * Th) { provisional (note, rh); return status; }
            }
        }
        else octaveChecked = true;
        if (note < rangeLow || note > rangeHigh) { stableCount = 0; return status; }

        // marge sur les voisins à ±1 et ±2 demi-tons de la période mesurée
        float worst = -2.f;
        bool any = false;
        for (int k : { -2, -1, 1, 2 })
        {
            const double tk = Th * std::pow (2.0, -k / 12.0);
            if (tk > tauN || tk < tauLo + 1 || tk > top - 1) continue;
            worst = std::max (worst, interp (tk));
            any = true;
        }
        if (! any) return status;
        const float margin = rh - worst;
        const bool sc = sameConsequence (note);
        const bool ok = sc ? (rh >= pr.shortcutScore && margin >= pr.shortcutMargin)
                           : (rh >= pr.minScore && margin >= pr.minMargin);
        if (! ok) { stableCount = 0; lastNote = -1; return status; }
        if (note == lastNote) ++stableCount; else { lastNote = note; stableCount = 1; }
        const int need = (sc || margin >= pr.fastMargin) ? 1 : 2;
        if (stableCount < need) return status;

#ifdef MAKAM_DEBUG_DECIDER
        std::fprintf (stderr, "dip=%.3f ", dbgDip); std::fprintf (stderr, "décision %d A=%.0f T=%.2f r=%.3f marge=%.3f sc=%d best=%.3f win=%d top=%d tauLo=%d\n", note, A, Th, rh, margin, (int) sc, best, win, top, tauLo);
#endif
        out.note = note; out.period = Th * dec; out.score = rh; out.margin = margin;
        out.shortcut = sc; out.octaveChecked = octaveChecked;
        active = false; status = Status::Decided;
        return status;
    }

    // Mémoire de note répétée : la note précédente (période P, en échantillons d'origine) est-elle rejouée ?
    // +1 confirmée, -1 contredite, 0 pas encore de quoi dire. Utilisable dès ~1,2 période.
    int checkRepeat (double periodFull) noexcept
    {
        if (! active) return 0;
        const double A = (double) (m - s + 1);
        const double tp = periodFull / dec;
        if (tp < tauLo + 1 || tp * 1.07 > tauHi - 1) return 0;
        if (A < 1.2 * tp * 1.06) return 0;
        if (energy < gate2 * A) return 0;
        const int top = std::min (tauHi, (int) std::ceil (tp * 1.07) + 1);
        const int bot = std::max (tauLo, (int) std::floor (tp * 0.94) - 1);
        for (int t = bot; t <= top; ++t) r[(size_t) t] = rAt (t);
        float rp = -2.f;
        for (int t = (int) std::floor (tp * 0.985); t <= (int) std::ceil (tp * 1.015); ++t) rp = std::max (rp, r[(size_t) t]);
        const float rn = std::max (interp (tp * std::pow (2.0, 1.0 / 12.0)), interp (tp * std::pow (2.0, -1.0 / 12.0)));
        if (rp >= 0.80f && rp - rn >= 0.05f) return 1;
        if (A >= 1.25 * tp && rp < 0.5f) return -1;
        return 0;
    }

    int provisionalNote() const noexcept { return provNote; }

private:
    inline float rAt (int t) const noexcept
    {
        const double e = ee[(size_t) t];
        return e > 1e-20 ? (float) (2.0 * xy[(size_t) t] / e) : 0.f;
    }

    inline float interp (double t) const noexcept
    {
        const int i = (int) std::floor (t);
        const float f = (float) (t - i);
        return (1.f - f) * r[(size_t) i] + f * r[(size_t) i + 1];
    }

    void refine (double T, double win, int top, double& Th, float& rh) const noexcept
    {
        const int a = std::max (tauLo + 1, (int) std::floor (T * (1.0 - win)));
        const int b = std::min (top - 1, (int) std::ceil (T * (1.0 + win)));
        int k = a;
        for (int t = a; t <= b; ++t) if (r[(size_t) t] > r[(size_t) k]) k = t;
        const float y0 = r[(size_t) k - 1], y1 = r[(size_t) k], y2 = r[(size_t) k + 1];
        const float den = y0 - 2.f * y1 + y2;
        double off = std::abs (den) > 1e-9f ? 0.5 * (y0 - y2) / den : 0.0;
        off = std::max (-0.5, std::min (0.5, off));
        Th = k + off;
        rh = y1 - 0.25f * (y0 - y2) * (float) off;
    }

    int nearestNote (double Td) const noexcept
    {
        return (int) std::lround (69.0 + 12.0 * std::log2 (fsd / Td / aref));
    }

    bool sameConsequence (int note) const noexcept
    {
        const float c0 = cents[(size_t) (note % 12)];
        for (int k : { -2, -1, 1, 2 })
            if (std::abs (cents[(size_t) (((note + k) % 12 + 12) % 12)] - c0) > 0.5f) return false;
        return true;
    }

    void provisional (int note, float) noexcept { provNote = note; }

    inline void accumulate (int64_t k) noexcept
    {
        const float x = hist[(size_t) (k & hmask)];
        const double x2 = (double) x * x;
        energy += x2;
        const int64_t avail = k - s;              // retards possibles : k − τ ≥ s
        const int top = (int) std::min<int64_t> (tauHi, avail);
        for (int t = tauLo; t <= top; ++t)
        {
            const float y = hist[(size_t) ((k - t) & hmask)];
            xy[(size_t) t] += (double) x * y;
            ee[(size_t) t] += x2 + (double) y * y;
        }
    }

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

    void designLowpass (double fc)
    {
        const double q[2] = { 0.5412, 1.3066 };
        const double w0 = 2.0 * 3.14159265358979323846 * fc / fs, c = std::cos (w0);
        for (size_t k = 0; k < 2; ++k)
        {
            const double alpha = std::sin (w0) / (2.0 * q[k]), a0 = 1.0 + alpha;
            lp[k].b0 = (float) ((1 - c) / 2 / a0); lp[k].b1 = (float) ((1 - c) / a0); lp[k].b2 = lp[k].b0;
            lp[k].a1 = (float) (-2 * c / a0);      lp[k].a2 = (float) ((1 - alpha) / a0);
        }
    }

    Params pr;
    double fs = 48000.0, fsd = 48000.0;
    int dec = 1;
    std::array<Biquad, 2> lp;
    std::vector<float> hist, r;
    std::vector<double> xy, ee, candT;
    std::vector<int> candNote;
    int64_t hmask = 0, m = -1, s = 0, fullCount = 0, nextEval = 0;
    int tauMaxAbs = 1000, tauLo = 2, tauHi = 1000, nCand = 0, maxCand = 68, lowAbs = 33, highAbs = 100;
    int rangeLow = -1, rangeHigh = -1;
    float aref = 0.f;
    std::array<float, 12> cents {};
    float gate2 = 1e-5f;
    double energy = 0.0, firstOkA = -1.0;
    bool active = false;
    Status status = Status::Idle;
    int lastNote = -1, stableCount = 0, provNote = -1;
#ifdef MAKAM_DEBUG_DECIDER
    float dbgDip = 0.f;
#endif
};

} // namespace makam
