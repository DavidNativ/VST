#pragma once
// Presets d'accordage (section 3.8) : ils fixent la note la plus grave possible, ce qui réduit le nombre de
// candidats de la détection rapide et les erreurs d'octave vers le grave.
// « Personnalisé » utilise le paramètre rangeLow. La note la plus aiguë vient toujours de rangeHigh.
#include <array>

namespace makam {

struct Tuning { const char* name; int lowestMidi; };

inline const std::array<Tuning, 5>& tunings()
{
    static const std::array<Tuning, 5> t {{
        { "Standard (Mi La Ré Sol Si Mi)", 40 },
        { "Drop D (Ré La Ré Sol Si Mi)",   38 },
        { "DADGAD",                        38 },
        { "Oud sur guitare (Do Fa La Ré Sol Do)", 36 },
        { "Personnalisé (tessiture)",      -1 },
    }};
    return t;
}

// bornes absolues acceptées par le moteur (dimensionnent les tampons)
constexpr int kLowestMidi = 33;    // La1, 55 Hz
constexpr int kHighestMidi = 100;  // Mi7, 2637 Hz

inline int effectiveLowMidi (int tuningPreset, int rangeLow)
{
    const auto& t = tunings();
    const int i = tuningPreset < 0 || tuningPreset >= (int) t.size() ? 0 : tuningPreset;
    const int low = t[(size_t) i].lowestMidi < 0 ? rangeLow : t[(size_t) i].lowestMidi;
    return low < kLowestMidi ? kLowestMidi : (low > 76 ? 76 : low);
}

} // namespace makam
