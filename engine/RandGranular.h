// Découpeur granulaire (RandGuitar, module 2b). Un tampon circulaire enregistre les 8 dernières secondes ;
// chaque événement est un grain relu depuis ce tampon. Tirés par grain (ordre fixe) : position (recul dans le
// passé), vitesse (demi-tons ; Harm. : octaves et quintes), lecture à l'envers, enveloppe, gain, Silence.
// Continuité : le grain sortant continue de jouer pendant le Lissage, fondu demi-cosinus vers le grain entrant.
// La tête de lecture ne rattrape jamais la tête d'écriture, et ne sort jamais du tampon (recul ajusté au tirage).
// Interpolation d'Hermite (4 points). Gel : l'écriture s'arrête, les grains rejouent un moment figé.
// 1 à 4 couches superposées, chacune avec sa propre horloge et sa graine (graine + 7919 x couche).
#pragma once

#include "RandEvents.h"

#include <array>
#include <vector>

namespace rnd
{

enum GrainEnv : int { EnvRandom = 0, EnvFlat, EnvHann, EnvPerc, EnvSwell };

struct GranularParams
{
    bool enabled = true;
    EventClockParams clock { 0, 80.0, 400.0, 0.0, 2.0, 10.0, 1.0, 1.0 };  // durée = longueur du grain
    double backLo = 0.05, backHi = 2.0;     // s : recul de la position de lecture
    double speedLo = -12.0, speedHi = 12.0; // demi-tons
    bool harmonic = true;                    // vitesses arrondies aux octaves et quintes
    double reverseProb = 25.0;               // %
    int envelope = EnvRandom;
    double gainLo = -6.0, gainHi = 0.0;      // dB
    double silenceProb = 0.0;                // % de grains sans effet (signal sec)
    int layers = 1;                          // 1 à 4
    bool freeze = false;
    double mix = 100.0;
    double outDb = 0.0;
};

class RandGranular
{
public:
    static constexpr int kMaxLayers = 4;
    static constexpr double kBufferSeconds = 8.0;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = (int64_t) std::ceil (kBufferSeconds * sr) + 16;
        bufL.assign ((size_t) size, 0.0f);
        bufR.assign ((size_t) size, 0.0f);
        for (auto& L : layer) L.clock.prepare (sr);
        reset();
    }

    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        written = 0;
        resetEvents();
    }

    // Reset des événements (bouton Reset, départ du transport) : le contenu du tampon est conservé.
    void resetEvents() noexcept
    {
        for (int k = 0; k < kMaxLayers; ++k)
        {
            layer[(size_t) k].clock.reset (seedfrom (P.clock.seed + 7919.0 * k));
            layer[(size_t) k].cur = Grain();
            layer[(size_t) k].old = Grain();
        }
    }

    void setParams (const GranularParams& p) noexcept { P = p; }
    const GranularParams& params() const noexcept { return P; }

    void process (double& l, double& r, const EventContext& ctx) noexcept
    {
        const double inL = std::isfinite (l) ? l : 0.0, inR = std::isfinite (r) ? r : 0.0;
        if (! P.freeze)
        {
            bufL[(size_t) (written % size)] = (float) inL;
            bufR[(size_t) (written % size)] = (float) inR;
            ++written;
        }
        const int nl = std::max (1, std::min (kMaxLayers, P.layers));
        double wL = 0.0, wR = 0.0;
        for (int k = 0; k < nl; ++k)
        {
            Layer& L = layer[(size_t) k];
            if (L.clock.tick (P.clock, ctx))
                newGrain (L);
            const double g = L.clock.fadeIn();
            double a, b;
            L.cur.render (*this, inL, inR, a, b);
            if (L.clock.fading())
            {
                double oa, ob;
                L.old.render (*this, inL, inR, oa, ob);
                a = oa * (1.0 - g) + a * g;
                b = ob * (1.0 - g) + b * g;
            }
            wL += a; wR += b;
        }
        const double norm = 1.0 / std::sqrt ((double) nl);
        wL *= norm; wR *= norm;
        const double m = P.enabled ? clampd (P.mix * 0.01, 0.0, 1.0) : 0.0;
        const double out = std::pow (10.0, P.outDb / 20.0);
        l = P.enabled ? out * (inL * (1.0 - m) + wL * m) : inL;
        r = P.enabled ? out * (inR * (1.0 - m) + wR * m) : inR;
        if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0; resetEvents(); }
    }

    // ---- affichage / tests
    int64_t writeHead() const noexcept { return written; }
    int64_t bufferSize() const noexcept { return size; }
    double grainReadPos (int k) const noexcept { return layer[(size_t) k].cur.pos; }   // index absolu (fractionnaire)
    double grainSpeed (int k) const noexcept { return layer[(size_t) k].cur.step; }
    bool grainSilent (int k) const noexcept { return layer[(size_t) k].cur.silent; }
    int64_t eventCount (int k) const noexcept { return layer[(size_t) k].clock.eventCount(); }
    // valeur du tampon (pour l'aperçu) : `ago` échantillons avant la tête d'écriture
    float bufferAt (int64_t ago) const noexcept { return bufL[(size_t) (((written - 1 - ago) % size + size) % size)]; }

private:
    struct Grain
    {
        bool active = false, silent = true;
        double pos = 0.0, step = 1.0;   // index absolu dans le tampon, pas de lecture (négatif = à l'envers)
        int env = EnvFlat;
        double len = 1.0, t = 0.0, gain = 1.0;
        double adv = 1.0;               // durée de lecture : longueur + marge du fondu (le grain sortant continue)
        double fadeOut = 1.0;           // après la fin du grain (mode Attaque) : extinction en 5 ms

        double envelope() const noexcept
        {
            const double ph = t / len;
            double e;
            switch (env)
            {
                case EnvHann:  e = ph < 1.0 ? std::pow (std::sin (kPi * ph), 2.0) : 0.0; break;
                case EnvPerc:  e = std::exp (-5.0 * std::fmin (ph, 1.0)) * std::fmin (1.0, t / 96.0); break;  // attaque ~2 ms
                case EnvSwell: e = std::exp (-5.0 * (1.0 - std::fmin (ph, 1.0))); break;
                default:       e = 1.0; break;
            }
            return e * fadeOut;
        }

        void render (const RandGranular& g, double dryL, double dryR, double& l, double& r) noexcept
        {
            if (! active) { l = r = 0.0; return; }
            if (silent) { l = dryL; r = dryR; return; }  // grain « Silence » : signal sec
            const double e = envelope() * gain;
            l = e * g.readHermite (g.bufL, pos);
            r = e * g.readHermite (g.bufR, pos);
            // avance ; au-delà de la longueur du grain, extinction en 5 ms (le grain ne lit jamais hors bornes)
            // garde-fou (gel activé pendant un grain qui lit en avant) : jamais au-delà de la tête d'écriture
            const bool blocked = step > 0.0 && pos + step > (double) g.written - 3.0;
            if (t < adv && ! blocked) pos += step;
            else fadeOut = std::fmax (0.0, fadeOut - 1.0 / (0.005 * g.sr));
            t += 1.0;
        }
    };

    struct Layer
    {
        EventClock clock;
        Grain cur, old;
    };

    double readHermite (const std::vector<float>& b, double pos) const noexcept
    {
        const double fl = std::floor (pos);
        const double f = pos - fl;
        auto at = [&] (int64_t i) { return (double) b[(size_t) (((i % size) + size) % size)]; };
        const int64_t i = (int64_t) fl;
        const double xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const double c1 = 0.5 * (x1 - xm1);
        const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
        const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    void newGrain (Layer& L) noexcept
    {
        L.old = L.cur;
        Grain g;
        g.active = true;
        // tirages, ordre fixe : position, vitesse, sens, enveloppe, gain, silence
        const double u1 = L.clock.draw(), u2 = L.clock.draw(), u3 = L.clock.draw();
        const double u4 = L.clock.draw(), u5 = L.clock.draw(), u6 = L.clock.draw();
        g.len = (double) std::max<int64_t> (1, L.clock.eventLength());
        g.adv = g.len + maxd (EventClock::kMinFadeMs, P.clock.smoothMs) * 0.001 * sr;
        // vitesse
        const double slo = mind (P.speedLo, P.speedHi), shi = maxd (P.speedLo, P.speedHi);
        double st = slo + (shi - slo) * u2;
        if (P.harmonic)
        {
            static constexpr double allowed[] = { -24, -19, -12, -7, 0, 7, 12, 19, 24 };
            double best = 1e9, pick = 0.0;
            for (double a : allowed)
                if (a >= slo - 1e-9 && a <= shi + 1e-9 && std::fabs (a - st) < best) { best = std::fabs (a - st); pick = a; }
            if (best > 1e8) pick = std::round (st);  // aucune octave/quinte dans la plage : demi-ton le plus proche
            st = pick;
        }
        const double ratio = std::pow (2.0, st / 12.0);
        const bool reverse = u3 < clampd (P.reverseProb * 0.01, 0.0, 1.0);
        g.step = reverse ? -ratio : ratio;
        // enveloppe
        g.env = P.envelope == EnvRandom ? EnvFlat + (int) std::floor (u4 * 3.999) : P.envelope;
        // gain
        const double glo = mind (P.gainLo, P.gainHi), ghi = maxd (P.gainLo, P.gainHi);
        g.gain = std::pow (10.0, (glo + (ghi - glo) * u5) / 20.0);
        g.silent = u6 < clampd (P.silenceProb * 0.01, 0.0, 1.0);
        // position : recul tiré, puis ajusté. Priorités : (1) ne jamais rattraper la tête d'écriture,
        // (2) ne jamais sortir du tampon de 8 s, (3) rester si possible dans ce qui a déjà été enregistré
        // (avant le début de l'enregistrement, le tampon est silencieux : sans danger).
        const double blo = maxd (0.001, mind (P.backLo, P.backHi)), bhi = maxd (blo, maxd (P.backLo, P.backHi));
        double back = (blo + (bhi - blo) * u1) * sr;
        const double cap = (double) size - 16.0;                                // profondeur maximale utilisable
        const double recorded = (double) std::min<int64_t> (written, size - 16);
        auto needFwd = [&] { return P.freeze ? ratio * g.adv + 4.0 : (ratio - 1.0) * g.adv + 4.0; };
        if (g.step > 0.0)
        {
            if (needFwd() > cap)  // grain trop long pour cette vitesse : on le raccourcit
            {
                const double k = P.freeze ? ratio : ratio - 1.0;
                g.adv = maxd (1.0, (cap - 4.0) / k);
                g.len = mind (g.len, g.adv);
            }
            back = maxd (mind (back, maxd (recorded - 4.0, needFwd())), needFwd());
        }
        else
        {
            if (ratio * g.adv + 8.0 > cap)
            {
                g.adv = maxd (1.0, (cap - 8.0) / ratio);
                g.len = mind (g.len, g.adv);
            }
            const double travel = ratio * g.adv;
            back = clampd (back, 4.0, cap - travel - 4.0);
            if (back + travel > recorded - 4.0)  // si possible, rester dans l'enregistré
                back = maxd (4.0, mind (back, recorded - 4.0 - travel));
        }
        g.pos = (double) written - back;
        L.cur = g;
    }

    GranularParams P;
    double sr = 48000.0;
    int64_t size = 1, written = 0;
    std::vector<float> bufL, bufR;
    std::array<Layer, kMaxLayers> layer;
};

} // namespace rnd
