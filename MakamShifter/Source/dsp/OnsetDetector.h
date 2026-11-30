#pragma once
// Détecteur d'attaque (v0.2) : sert d'ancre t0 à la détection rapide et à l'attaque douce.
//
//  - Passe-haut 4e ordre à 2 kHz : l'attaque du médiator (ou de l'ongle) est large bande, alors qu'une note
//    tenue n'a presque plus d'énergie là-haut au bout de quelques dizaines de ms (les harmoniques aigus d'une
//    corde s'éteignent les premiers). Le rapport crête rapide / crête lente y est donc bien plus franc qu'en
//    large bande, et ne dépend pas de la fréquence d'échantillonnage (toutes les constantes sont en secondes).
//    En v0.1, la comparaison se faisait en large bande avec une crête rapide relâchée en 20 ms : à 96 kHz,
//    les crêtes d'une note grave tenue suffisaient à franchir +6 dB.
//  - Crête rapide : attaque 0,3 ms, relâchement 5 ms. Crête lente : elle suit la crête rapide avec une
//    attaque de 50 ms et un relâchement de 300 ms. Attaque si rapide > lente × sensibilité (défaut +6 dB)
//    et si le signal large bande dépasse le seuil.
//  - Référence = min(crête lente, maximum de la crête rapide entre 10 et 2 ms avant). La crête lente seule
//    garde la mémoire de l'attaque précédente : en staccato (8 notes/s, corde étouffée 20 ms avant la note
//    suivante), elle valait encore 0,75 fois les aigus de la nouvelle attaque et 2 à 5 attaques sur 24 étaient
//    ratées (scénario B, 96 kHz). Le « passé récent » voit, lui, que la corde a été étouffée.
//  - Les 50 premières ms après une remise à zéro sont ignorées (enveloppes encore vides).
//  - Réarmement : après une attaque, il faut que le rapport repasse sous 1 + 0,3 × (sensibilité − 1)
//    (×1,3 à +6 dB) avant d'en accepter une autre. Sans ça, sur une note aux aigus tenus, la crête lente
//    (50 ms) n'avait pas rattrapé la crête rapide à la fin de la période réfractaire : nouvelle attaque
//    40 ms après la vraie (mesuré sur le scénario A).
//  - Période réfractaire de 40 ms : en dessous, deux attaques successives seraient du trémolo au médiator
//    (16 notes/s), hors du jeu visé ; au-dessus, on raterait des notes répétées rapides.
//  - Datation rétroactive : t0 = premier échantillon de la montée au-dessus de 25 % de la crête (ou début de
//    la montée si la note précédente garde des aigus au-dessus de ce niveau), cherché en remontant depuis la crête (au plus 3 ms avant le franchissement du seuil). La crête est attendue
//    0,5 ms après le franchissement. Précision mesurée : voir tests/REPORT.md.
#include <cmath>
#include <cstdint>
#include <vector>
#include <array>
#include <algorithm>

namespace makam {

class OnsetDetector
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        designHighpass (2000.0);
        fastA = coef (0.0003); fastR = coef (0.005);
        slowA = coef (0.050);  slowR = coef (0.300); slowRFast = coef (0.030);
        bbA = coef (0.0005);   bbR = coef (0.020);
        int n = 1; while (n < (int) (0.016 * fs)) n <<= 1;
        hist.assign ((size_t) n, 0.f); hmask = n - 1;
        refractoryLen = (int) std::lround (0.040 * fs);
        confirmLen = std::max (1, (int) std::lround (0.0005 * fs));
        backLimit = (int) std::lround (0.003 * fs);
        blockLen = std::max (1, (int) std::lround (0.001 * fs));
        warmup = (int64_t) std::lround (0.050 * fs);
        reset();
    }

    void reset()
    {
        for (auto& b : hp) b.z1 = b.z2 = 0.f;
        fast = slow = bb = 0.f;
        confirming = false; armed = true; refractoryUntil = -1; lastT0 = -1;
        std::fill (hist.begin(), hist.end(), 0.f);
        blocks.fill (0.f); blockIdx = 0; blockPos = 0; blockMax = 0.f; recent = 0.f;
    }

    void setParams (float sensitivityDb, float gateDb) noexcept
    {
        ratio = std::pow (10.f, sensitivityDb / 20.f);
        rearm = 1.f + 0.3f * (ratio - 1.f);
        gate = std::pow (10.f, gateDb / 20.f);
    }

    // Traite l'échantillon d'index n. Renvoie vrai quand une attaque est datée (t0 dans onsetTime()).
    bool process (float x, int64_t n) noexcept
    {
        float h = x;
        for (auto& b : hp) h = b.tick (h);
        const float a = std::abs (h), ax = std::abs (x);
        fast += (a - fast) * (a > fast ? fastA : fastR);
        // la crête lente suit la crête rapide ; elle relâche 10 fois plus vite quand les aigus se sont
        // clairement éteints (rapide < lente / 4) : sinon une attaque forte rendait le détecteur sourd aux
        // attaques douces pendant plusieurs centaines de ms (Mi2 joué au doigt après un Ré3 au médiator,
        // scénario A : crête lente encore à 30 fois les aigus restants 400 ms après)
        slow += (fast - slow) * (fast > slow ? slowA : (fast < 0.25f * slow ? slowRFast : slowR));
        if (! armed && fast < rearm * slow) armed = true;   // réarmement : par rapport à la crête lente
        bb   += (ax - bb) * (ax > bb ? bbA : bbR);
        hist[(size_t) (n & hmask)] = fast;
        // maximum de la crête rapide par tranche de 1 ms (référence « passé récent »)
        blockMax = std::max (blockMax, fast);
        if (++blockPos >= blockLen)
        {
            blocks[(size_t) (blockIdx & 15)] = blockMax; ++blockIdx; blockMax = 0.f; blockPos = 0;
            recent = 0.f;
            for (int k = 2; k <= 10; ++k) recent = std::max (recent, blocks[(size_t) ((blockIdx - k) & 15)]);
        }
        if (n < warmup) return false;
        const float ref = std::min (slow, recent);

        if (! confirming)
        {
            if (armed && n >= refractoryUntil && bb > gate && fast > ratio * ref + 1e-7f && fast > 0.03f * gate)
            {
                confirming = true; armed = false; peak = fast; peakIdx = n; confirmEnd = n + confirmLen; trigIdx = n;
            }
            return false;
        }
        if (fast > peak) { peak = fast; peakIdx = n; }
        if (n < confirmEnd) return false;

        // remonter depuis la crête jusqu'au premier échantillon sous 25 % de la crête
        const int64_t oldest = std::max (n - (int64_t) hist.size() + 2, trigIdx - backLimit);
        int64_t i = peakIdx;
        while (i > oldest && i > lastT0)
        {
            const float prev = hist[(size_t) ((i - 1) & hmask)], cur = hist[(size_t) (i & hmask)];
            if (prev < 0.25f * peak) break;
            // début de la montée : l'enveloppe ne descend plus en remontant le temps (les aigus d'une note
            // précédente encore audible restent au-dessus de 25 % : t0 sortait jusqu'à 2,1 ms trop tôt, scénario E)
            if (prev >= cur && cur <= 0.5f * peak) break;
            --i;
        }
        t0 = i;
        lastT0 = t0;
        confirming = false;
        refractoryUntil = t0 + refractoryLen;
        return true;
    }

    int64_t onsetTime() const noexcept { return t0; }
    float onsetPeak() const noexcept { return peak; }
    int64_t triggerTime() const noexcept { return trigIdx; }
    float broadbandLevel() const noexcept { return bb; }
    float fastEnv() const noexcept { return fast; }
    float slowEnv() const noexcept { return slow; }
    bool isArmed() const noexcept { return armed; }

private:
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

    void designHighpass (double fc)
    {
        const double q[2] = { 0.5412, 1.3066 };   // Butterworth 4e ordre
        const double w0 = 2.0 * 3.14159265358979323846 * fc / fs, c = std::cos (w0);
        for (size_t k = 0; k < 2; ++k)
        {
            const double alpha = std::sin (w0) / (2.0 * q[k]), a0 = 1.0 + alpha;
            hp[k].b0 = (float) ((1 + c) / 2 / a0); hp[k].b1 = (float) (-(1 + c) / a0); hp[k].b2 = hp[k].b0;
            hp[k].a1 = (float) (-2 * c / a0);      hp[k].a2 = (float) ((1 - alpha) / a0);
        }
    }

    float coef (double seconds) const { return (float) (1.0 - std::exp (-1.0 / (seconds * fs))); }

    double fs = 48000.0;
    std::array<Biquad, 2> hp;
    float fastA = 0, fastR = 0, slowA = 0, slowR = 0, slowRFast = 0, bbA = 0, bbR = 0;
    float fast = 0, slow = 0, bb = 0, ratio = 2.f, gate = 0.003f, peak = 0;
    std::vector<float> hist;
    int64_t hmask = 0;
    bool confirming = false, armed = true;
    float rearm = 1.3f, blockMax = 0.f, recent = 0.f;
    std::array<float, 16> blocks {};
    int64_t blockIdx = 0, warmup = 2400;
    int blockPos = 0, blockLen = 48;
    int backLimit = 144;
    int64_t peakIdx = 0, confirmEnd = 0, refractoryUntil = -1, t0 = 0, lastT0 = -1, trigIdx = 0;
    int refractoryLen = 1920, confirmLen = 24;
};

} // namespace makam
