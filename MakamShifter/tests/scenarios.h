#pragma once
// Scénarios synthétiques A à I (section 5 des instructions).
// Chaque scénario donne : le signal, les notes attendues, et l'évolution des réglages (table, pédale).
#include "guitar_synth.h"
#include "dsp/MakamPresets.h"
#include <array>
#include <string>

namespace scen {

struct TableState
{
    double t = 0.0;                    // instant d'application (s)
    std::array<float, 12> offsets {};  // cents par classe de hauteur
    bool manual = false;               // pédale
};

struct Scenario
{
    std::string name, description;
    gsynth::Rendered r;
    std::vector<TableState> timeline;  // au moins un état, à t = 0
    std::vector<std::pair<std::string, float>> settings;   // réglages v0.2 propres au scénario
};

inline std::array<float, 12> presetTable (int presetIndex, int root)
{
    std::array<float, 12> t {};
    const auto& p = makam::presets()[(size_t) presetIndex];
    for (int i = 0; i < 12; ++i) t[(size_t) ((root + i) % 12)] = p.rel[(size_t) i];
    return t;
}
inline std::array<float, 12> bayatiD() { return presetTable (1, 2); }   // Mi -> -50 c

// Applique la table en vigueur à chaque note ; découpe les notes tenues aux changements de réglage.
inline void assignExpected (Scenario& s, double fs, float manualCents = -50.f)
{
    std::vector<gsynth::Truth> out;
    for (const auto& n : s.r.notes)
    {
        long start = n.t0;
        bool first = true;
        for (size_t k = 0; k <= s.timeline.size(); ++k)
        {
            const long tc = k < s.timeline.size() ? (long) std::lround (s.timeline[k].t * fs) : (1L << 40);
            if (tc <= start) continue;
            // état en vigueur sur [start, tc)
            const TableState* st = &s.timeline[0];
            for (const auto& ts : s.timeline) if ((long) std::lround (ts.t * fs) <= start) st = &ts;
            gsynth::Truth seg = n;
            seg.t0 = start;
            seg.tEnd = std::min (n.tEnd, tc);
            seg.expectedCents = st->offsets[(size_t) (n.midi % 12)] + (st->manual ? manualCents : 0.f);
            if (! first) { seg.legato = true; seg.flags |= 1; }
            if (seg.tEnd > seg.t0) out.push_back (seg);
            first = false;
            if (tc >= n.tEnd) break;
            start = tc;
        }
    }
    s.r.notes = out;
}

inline Scenario make (const std::string& id, double fs)
{
    using gsynth::NoteSpec;
    Scenario s;
    s.name = id;
    std::vector<NoteSpec> sc;
    sc.reserve (256);   // note() rend un pointeur dans le vecteur
    double total = 1.0;
    const double hard[3] = { 0.35, 0.65, 0.95 };   // dureté d'attaque : doigt, médiator souple, médiator dur
    s.timeline.push_back ({ 0.0, bayatiD(), false });

    auto note = [&] (double t, double dur, int midi, int i, double amp = 0.5)
    {
        NoteSpec n; n.t = t; n.dur = dur; n.midi = midi; n.hardness = hard[i % 3]; n.amp = amp * (0.8 + 0.1 * (i % 3));
        sc.push_back (n);
        return &sc.back();
    };

    if (id == "A")
    {
        s.description = "Mélodie Bayati sur Ré, 3 octaves (base v0.1)";
        const int mel[] = { 50, 52, 53, 55, 57, 55, 53, 52, 50, 40, 45, 52, 62, 64, 65, 64, 62, 76, 74 };
        double t = 0.2; int i = 0;
        for (int m : mel) { note (t, 0.40, m, i++); t += 0.42; }
        total = t + 0.6;
    }
    else if (id == "B")
    {
        s.description = "Staccato 8 notes/s, Mi Fa Mi Ré (octaves 3 et 4)";
        const int pat[] = { 52, 53, 52, 50 };
        double t = 0.2; int i = 0;
        for (int oct = 0; oct < 2; ++oct)
            for (int rep = 0; rep < 3; ++rep)
                for (int m : pat) { note (t, 0.105, m + 12 * oct, i++); t += 0.125; }
        total = t + 0.5;
    }
    else if (id == "C")
    {
        s.description = "Notes répétées : Mi Mi Mi Mi (Mi3, Mi4, Mi2), puis Mi3 Mi3 Fa3 Mi3";
        const int seq[] = { 52, 52, 52, 52, 64, 64, 64, 64, 40, 40, 40, 40, 52, 52, 53, 52 };
        double t = 0.2; int i = 0;
        for (int m : seq) { note (t, 0.23, m, i++); t += 0.25; }
        total = t + 0.5;
    }
    else if (id == "D")
    {
        s.description = "Legato sans attaque : Ré -> Mi -> Fa sur la même corde (hammer-on), puis pull-off Fa -> Mi -> Ré";
        const int groups[3][3] = { { 50, 52, 53 }, { 62, 64, 65 }, { 53, 52, 50 } };
        double t = 0.2; int i = 0;
        for (auto& g : groups)
        {
            for (int k = 0; k < 3; ++k)
            {
                auto* n = note (t + 0.3 * k, 0.3, g[k], i++);
                n->legato = k > 0;
                if (k < 2) n->muteAfter = 0.015;   // la note suivante remplace celle-ci au même instant
            }
            t += 1.2;
        }
        total = t + 0.3;
    }
    else if (id == "E")
    {
        s.description = "Recouvrement : la note précédente sonne encore à -12 dB pendant 80 ms (autre corde)";
        const int seq[] = { 50, 52, 53, 52, 57, 64, 62, 64 };
        double t = 0.2; int i = 0;
        for (int m : seq)
        {
            auto* n = note (t, 0.40 + 0.08, m, i);
            n->string = i % 2;
            n->duckAt = 0.40; n->duckGain = 0.25;      // -12 dB à l'attaque de la note suivante
            ++i; t += 0.40;
        }
        total = t + 0.6;
    }
    else if (id == "F")
    {
        s.description = "Vibrato ±15 c à 6 Hz sur Mi3 et Mi4 tenus, bend +80 c sur Mi3 et Ré3 (la note ne doit pas changer)";
        auto vib = [] (double t) { return t < 0.25 ? 0.0 : 15.0 * std::sin (2.0 * gsynth::kPi * 6.0 * (t - 0.25)) * std::min (1.0, (t - 0.25) / 0.1); };
        auto bend = [] (double t)
        {
            if (t < 0.3) return 0.0;
            if (t < 0.45) return 80.0 * (t - 0.3) / 0.15;
            if (t < 0.85) return 80.0;
            if (t < 1.0) return 80.0 * (1.0 - (t - 0.85) / 0.15);
            return 0.0;
        };
        double t = 0.2;
        auto* a = note (t, 1.4, 52, 1); a->mod = vib; a->t60 = 5.0; t += 1.5;
        auto* b = note (t, 1.4, 64, 2); b->mod = vib; b->t60 = 5.0; t += 1.5;
        auto* c = note (t, 1.3, 52, 0); c->mod = bend; c->t60 = 5.0; t += 1.4;
        auto* d = note (t, 1.3, 50, 1); d->mod = bend; d->t60 = 5.0; t += 1.4;
        total = t + 0.3;
    }
    else if (id == "G")
    {
        s.description = "Mélodie A avec bruit de fond à -60 dBFS et ronflette 50 Hz";
        const int mel[] = { 50, 52, 53, 55, 57, 55, 53, 52, 50, 40, 45, 52, 62, 64, 65, 64, 62, 76, 74 };
        double t = 0.4; int i = 0;
        for (int m : mel) { note (t, 0.40, m, i++); t += 0.42; }
        total = t + 0.6;
    }
    else if (id == "J")
    {
        s.description = "Accordage Drop D (preset) : Ré2 grave, Mi2, Fa2, Ré2, puis Ré3 Mi3";
        s.settings.push_back ({ "tuningPreset", 1.f });
        const int seq[] = { 38, 40, 41, 38, 50, 52 };
        double t = 0.2; int i = 0;
        for (int m : seq) { note (t, 0.40, m, i++); t += 0.42; }
        total = t + 0.5;
    }
    else if (id == "I")
    {
        s.description = "Changement de preset et pédale pendant une note tenue (Mi3 puis Ré3)";
        auto* a = note (0.2, 2.4, 52, 1); a->amp = 0.6; a->t60 = 8.0;
        auto* b = note (2.8, 2.4, 50, 1); b->amp = 0.6; b->t60 = 8.0;
        total = 5.6;
        const auto temp = presetTable (9, 0);
        s.timeline.push_back ({ 0.8, temp, false });      // preset -> Tempéré
        s.timeline.push_back ({ 1.4, temp, true });       // pédale (-50 c partout)
        s.timeline.push_back ({ 2.0, temp, false });      // pédale relâchée
        s.timeline.push_back ({ 2.7, bayatiD(), false }); // retour Bayati avant le Ré
        s.timeline.push_back ({ 3.4, bayatiD(), true });  // pédale sur le Ré tenu
        s.timeline.push_back ({ 4.2, bayatiD(), false });
    }
    else return s;

    s.r = gsynth::render (sc, fs, total);
    if (id == "G")
    {
        std::mt19937 rng (11);
        std::normal_distribution<double> g (0.0, 1.0);
        const double noise = std::pow (10.0, -60.0 / 20.0), hum = std::pow (10.0, -54.0 / 20.0);
        for (size_t k = 0; k < s.r.x.size(); ++k)
        {
            const double tt = (double) k / fs;
            s.r.x[k] += (float) (noise * g (rng) + hum * (std::sin (2 * gsynth::kPi * 50 * tt) + 0.5 * std::sin (2 * gsynth::kPi * 100 * tt + 0.3)
                                                         + 0.3 * std::sin (2 * gsynth::kPi * 150 * tt + 1.1)) / 1.24);
        }
    }
    for (auto& n : s.r.notes) if (id == "E") n.flags |= 2;
    assignExpected (s, fs);
    return s;
}

inline const char* allIds() { return "ABCDEFGIJ"; }

} // namespace scen
