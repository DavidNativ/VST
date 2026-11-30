#pragma once
// Guitare de synthèse pour le harnais (Karplus-Strong à retard fractionnaire variable).
//
// Ce qu'elle reproduit, parce que la détection y est sensible :
//  - dureté d'attaque variable : brillance de l'excitation + bruit de médiator large bande (hors boucle) ;
//  - position du médiator (peigne sur l'excitation) ;
//  - légère surtension à l'attaque (la corde sonne quelques cents trop haut puis redescend) ;
//  - hammer-on / pull-off : la longueur de corde change sans nouvelle excitation ;
//  - vibrato et bend : retard de boucle modulé échantillon par échantillon (lecture d'Hermite) ;
//  - étouffement de fin de note.
// La hauteur « vraie » n'est pas utilisée par l'analyse (elle mesure l'entrée elle-même) ;
// elle sert seulement à savoir quelle note est attendue.
#include <cmath>
#include <random>
#include <vector>
#include <functional>
#include <algorithm>

namespace gsynth {

constexpr double kPi = 3.14159265358979323846;

inline double midiHz (double m, double aref = 440.0) { return aref * std::pow (2.0, (m - 69.0) / 12.0); }

class KSString
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        int n = 1; while (n < (int) (fs / 25.0) + 64) n <<= 1;
        buf.assign ((size_t) n, 0.0); mask = n - 1; w = 0;
    }

    // hardness : 0 = pulpe du doigt, 1 = médiator dur. t60 : temps de décroissance de 60 dB (s).
    void pluck (double hz, double amp, double hardness, std::mt19937& rng, double t60 = 3.0,
                double pickPos = 0.17, double sharpCents = 6.0)
    {
        for (auto& v : buf) v *= 0.05;            // le médiator arrête l'essentiel de la vibration précédente
        outGain = outTarget = 1.0;
        setHz (hz);
        setT60 (t60);
        sharp = sharpCents; tSinceExc = 0;
        const int P = std::max (4, (int) std::lround (period));
        std::uniform_real_distribution<double> u (-1.0, 1.0);
        // brillance de l'excitation : passe-bas à un pôle de 700 Hz (doux) à 7 kHz (dur)
        const double fc = 700.0 * std::pow (10.0, hardness);
        const double a = 1.0 - std::exp (-2.0 * kPi * fc / fs);
        std::vector<double> e ((size_t) P);
        double z = 0.0;
        for (int i = 0; i < 3 * P; ++i) { z += a * (u (rng) - z); if (i >= 2 * P) e[(size_t) (i - 2 * P)] = z; }
        const int pp = std::max (1, (int) std::lround (pickPos * P));
        exc.assign ((size_t) P, 0.0);
        double m = 1e-12;
        for (int i = 0; i < P; ++i) { exc[(size_t) i] = e[(size_t) i] - (i >= pp ? e[(size_t) (i - pp)] : 0.0); m = std::max (m, std::abs (exc[(size_t) i])); }
        for (auto& v : exc) v *= amp / m;
        epos = 0;
        // bruit de médiator : salve large bande de 0,6 à 1,4 ms, hors boucle (dérivée = passe-haut)
        const int cl = (int) ((0.0006 + 0.0008 * hardness) * fs);
        click.assign ((size_t) cl, 0.0);
        double prev = 0.0;
        for (int i = 0; i < cl; ++i)
        {
            const double nz = u (rng), env = std::sin (kPi * (i + 0.5) / cl);
            click[(size_t) i] = 0.35 * amp * hardness * env * (nz - prev); prev = nz;
        }
        cpos = 0;
    }

    void setHz (double hz) { period = fs / hz; }                    // changement brusque (legato)
    void setT60 (double t60) { decayPerSample = decayTarget = std::pow (10.0, -3.0 / (fs * t60)); }
    // étouffement : la décroissance change progressivement (3 ms) ; un changement brusque du gain de boucle
    // multiplie d'un coup la période suivante et crée un clic (faux départ d'attaque)
    void mute (double seconds) { decayTarget = std::pow (10.0, -3.0 / (fs * seconds)); }
    void scale (double g) { for (auto& v : buf) v *= g; }           // perte d'énergie d'un hammer-on
    void duck (double g) { outTarget = g; }                         // recouvrement : atténuation douce (2 ms)

    // modulation de hauteur en cents (vibrato, bend), appelée avant chaque tick
    double modCents = 0.0;

    double tick()
    {
        const double sm = 1.0 - std::exp (-1.0 / (0.003 * fs));
        decayPerSample = std::exp (std::log (decayPerSample) + (std::log (decayTarget) - std::log (decayPerSample)) * sm);
        outGain += (outTarget - outGain) * (1.0 - std::exp (-1.0 / (0.002 * fs)));
        const double cents = modCents + sharp * std::exp (-tSinceExc / (0.08 * fs));
        ++tSinceExc;
        const double P = period * std::pow (2.0, -cents / 1200.0);
        // filtre de boucle FIR [1-s, s] : retard de groupe s ; gain par période = decay^P
        constexpr double s = 0.3;
        const double g = std::pow (decayPerSample, P);
        const double v = read ((double) w - (P - s));
        double y = g * ((1.0 - s) * v + s * vPrev);
        vPrev = v;
        if (epos < exc.size()) y += exc[epos++];
        buf[(size_t) (w & mask)] = y; ++w;
        double out = y;
        if (cpos < click.size()) out += click[cpos++];
        return out * outGain;
    }

private:
    double read (double pos) const
    {
        const auto i = (long long) std::floor (pos);
        const double f = pos - (double) i;
        auto at = [this] (long long k) { return buf[(size_t) (k & mask)]; };
        const double xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const double c1 = 0.5 * (x1 - xm1), c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2, c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    double fs = 48000.0, period = 100.0, decayPerSample = 0.99999, decayTarget = 0.99999, sharp = 0.0, vPrev = 0.0;
    double outGain = 1.0, outTarget = 1.0;
    double tSinceExc = 1e9;
    std::vector<double> buf, exc, click;
    long long mask = 0, w = 0;
    size_t epos = 0, cpos = 0;
};

// ---------------------------------------------------------------------------------------------
// Partition : liste d'événements sur une ou deux cordes, rendue en mono (comme une DI).

struct NoteSpec
{
    double t = 0.0;          // début (s)
    double dur = 0.4;        // durée jusqu'à l'étouffement (s)
    int midi = 60;
    double amp = 0.5;
    double hardness = 0.6;
    double t60 = 3.0;        // décroissance de 60 dB (s)
    bool legato = false;     // true : hammer-on / pull-off sur la corde en cours, pas d'excitation
    int string = 0;          // 0 ou 1 (recouvrement)
    double muteAfter = 0.015;// étouffement en fin de note (s) ; < 0 : laisser sonner
    double duckAt = -1.0;    // recouvrement : instant (depuis le début) où la note est atténuée...
    double duckGain = 1.0;   // ... de ce facteur (elle continue de sonner jusqu'à dur)
    std::function<double (double)> mod;  // cents en fonction du temps depuis le début (vibrato, bend)
};

struct Truth
{
    long t0 = 0, tEnd = 0;   // échantillons : attaque réelle (début de l'excitation), fin
    int midi = 60;
    bool legato = false;
    double expectedCents = 0.0;
    int flags = 0;           // 1 = changement de réglage (scénario I), 2 = recouvrement
};

struct Rendered
{
    std::vector<float> x;
    std::vector<Truth> notes;
};

inline Rendered render (const std::vector<NoteSpec>& score, double fs, double totalSeconds, unsigned seed = 7)
{
    Rendered r;
    r.x.assign ((size_t) (totalSeconds * fs), 0.f);
    KSString str[2];
    str[0].prepare (fs); str[1].prepare (fs);
    std::mt19937 rng (seed);

    struct Active { const NoteSpec* spec; long start; bool muted; };
    std::vector<Active> act;
    std::vector<const NoteSpec*> pending;
    for (const auto& n : score) pending.push_back (&n);
    std::sort (pending.begin(), pending.end(), [] (auto* a, auto* b) { return a->t < b->t; });
    size_t next = 0;
    const NoteSpec* current[2] = { nullptr, nullptr };
    long currentStart[2] = { 0, 0 };

    for (long n = 0; n < (long) r.x.size(); ++n)
    {
        while (next < pending.size() && (long) std::lround (pending[next]->t * fs) <= n)
        {
            const auto* s = pending[next++];
            auto& k = str[s->string];
            if (s->legato) { k.setHz (midiHz (s->midi)); k.scale (0.85); }
            else k.pluck (midiHz (s->midi), s->amp, s->hardness, rng, s->t60);
            current[s->string] = s; currentStart[s->string] = n;
            Truth t; t.t0 = n; t.tEnd = n + (long) ((s->duckAt >= 0.0 ? s->duckAt : s->dur) * fs); t.midi = s->midi; t.legato = s->legato;   // recouvrement : la note suivante prend le relais
            r.notes.push_back (t);
        }
        double y = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            if (const auto* s = current[c])
            {
                const double ts = (double) (n - currentStart[c]) / fs;
                str[c].modCents = s->mod ? s->mod (ts) : 0.0;
                if (s->duckAt >= 0.0 && n - currentStart[c] == (long) std::lround (s->duckAt * fs)) str[c].duck (s->duckGain);
                if (s->muteAfter >= 0.0 && ts >= s->dur) { str[c].mute (s->muteAfter); current[c] = nullptr; }
            }
            y += str[c].tick();
        }
        r.x[(size_t) n] = (float) y;
    }
    return r;
}

} // namespace gsynth
