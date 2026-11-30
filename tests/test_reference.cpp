// Compare le moteur C++ aux vecteurs de reference/rand_ref.py (canal gauche, 48 kHz).
// Usage : test_reference <dossier vectors>
#include "../engine/RandSynth.h"

#include <cstdio>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

struct Note { int at, pitch, vel; };

static std::vector<double> render (int n, const std::vector<Note>& notes,
                                   const std::function<void (rnd::SynthParams&)>& set,
                                   const std::function<void (rnd::LfoParams&, rnd::ModParams&)>& setMod = {})
{
    rnd::RandSynth s;
    s.options().compatM4L = true;
    set (s.params());
    if (setMod) setMod (s.lfoParams(), s.modParams());
    s.prepare (48000.0);
    std::vector<double> out ((size_t) n);
    size_t ni = 0;
    for (int i = 0; i < n; ++i)
    {
        while (ni < notes.size() && notes[ni].at <= i)
        {
            s.noteOn (notes[ni].pitch, notes[ni].vel);  // vel 0 = note-off
            ++ni;
        }
        double l, r;
        s.renderSample (l, r);
        out[(size_t) i] = l;
    }
    return out;
}

static std::vector<double> load (const std::string& path)
{
    std::vector<double> v;
    std::ifstream f (path);
    std::string line;
    while (std::getline (f, line))
        if (! line.empty())
            v.push_back (std::stod (line));
    return v;
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "vectors";
    struct Case { const char* name; std::function<std::vector<double>()> fn; };
    const std::vector<Case> cases = {
        { "synth_drone_dirty", [] { return render (48000, {}, [] (auto& p) { p.drone = 1; p.clean = 0; }); } },
        { "synth_drone_clean100", [] { return render (48000, {}, [] (auto& p) { p.drone = 1; p.clean = 100; p.spread = 12; }); } },
        { "synth_notes_glitch", [] {
              return render (48000, { { 0, 48, 100 }, { 6000, 48, 0 }, { 12000, 55, 90 }, { 18000, 55, 0 }, { 24000, 60, 110 }, { 30000, 60, 0 } },
                             [] (auto& p) { p.durlo = 0.25; p.durhi = 4; p.spread = 18; p.wsil = 30; p.clean = 0; p.atk = 1; p.rel = 80; });
          } },
        // LFO interne (portage VST), mêmes cas que rand_ref.py
        { "synth_lfo_global_spread", [] {
              return render (48000, { { 0, 48, 100 }, { 12000, 55, 90 }, { 24000, 60, 110 }, { 36000, 60, 0 } },
                             [] (auto& p) { p.spread = 6; },
                             [] (rnd::LfoParams& l, rnd::ModParams& m) {
                                 l.durlo = 50; l.durhi = 400; l.frqlo = 2; l.frqhi = 8;
                                 m.slots[0] = { rnd::ModSpread, 60, 50 };
                             });
          } },
        { "synth_lfo_pervoice_pitch_drone", [] {
              return render (48000, {}, [] (auto& p) { p.drone = 1; p.dvoices = 4; },
                             [] (rnd::LfoParams& l, rnd::ModParams& m) {
                                 l.durlo = 30; l.durhi = 300; l.frqlo = 1; l.frqhi = 6; l.startmode = 1;
                                 m.perVoice = true;
                                 m.slots[0] = { rnd::ModPitch, 10, 50 };
                                 m.slots[1] = { rnd::ModVol, 40, 50 };
                             });
          } },
    };

    int failures = 0;
    for (const auto& c : cases)
    {
        const auto ref = load (dir + "/" + c.name + ".txt");
        const auto got = c.fn();
        if (ref.size() != got.size())
        {
            std::printf ("%-24s TAILLE %zu vs %zu\n", c.name, got.size(), ref.size());
            ++failures;
            continue;
        }
        double maxErr = 0.0;
        size_t exact = 0, firstDiff = ref.size();
        for (size_t i = 0; i < ref.size(); ++i)
        {
            const double e = std::fabs (ref[i] - got[i]);
            if (e == 0.0) ++exact;
            else if (firstDiff == ref.size()) firstDiff = i;
            if (e > maxErr) maxErr = e;
        }
        const bool ok = maxErr < 1e-9;
        std::printf ("%-24s %s  erreur max %.3e  identiques au bit %zu/%zu", c.name, ok ? "OK  " : "ECHEC",
                     maxErr, exact, ref.size());
        if (firstDiff < ref.size()) std::printf ("  (1re diff à %zu)", firstDiff);
        std::printf ("\n");
        if (! ok) ++failures;
    }
    return failures == 0 ? 0 : 1;
}
