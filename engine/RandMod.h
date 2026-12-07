// Modulation interne de RandSynth par le LFO : cibles, plages, slots.
//
// Formule (celle de RandLFO, rendue additive) : dans l'espace normalisé 0..1 de la cible,
//   n = norm(potard) + (offset + prof * 0,5 * y - 0,5), borné à [0, 1], puis ramené dans les unités de la cible.
// Avec Offset = 50 % (défaut), le potard reste la valeur centrale ; Prof. = 100 % balaie ± la moitié de la plage.
// Plusieurs slots sur la même cible s'additionnent.
#pragma once

#include "RandEngine.h"

namespace rnd
{

enum ModTarget : int
{
    ModNone = 0,
    ModPitch,    // Hauteur (drone ; décale aussi les notes MIDI du même nombre de demi-tons)
    ModSpread, ModDurLo, ModDurHi, ModAmpLo, ModAmpHi,
    ModWSin, ModWTri, ModWSaw, ModWRamp, ModWSqr, ModWSil,
    ModPull, ModSmoo,
    ModVol, ModWidth, ModClean, ModDetune,
    ModVocFormant,  // formants du vocodeur (appliqués par le processeur ; LFO global même en mode par voix)
    ModTrkOct,      // octave du suivi guitare (appliquée par le processeur, arrondie à l'octave ; LFO global)
    ModTargetCount
};

// Cibles appliquées en continu (lissées sur 2 ms) ; les autres ne comptent qu'à la création d'un événement.
inline bool modIsContinuous (int t) noexcept
{
    return t == ModPitch || t == ModVol || t == ModWidth || t == ModClean || t == ModDetune || t == ModVocFormant
        || t == ModTrkOct;
}

struct ModRange { double lo, hi, skew; };

// Mêmes plages et même courbure que les paramètres du plugin (Parameters.cpp).
inline ModRange modRange (int t) noexcept
{
    switch (t)
    {
        case ModPitch:  return { 24.0, 108.0, 1.0 };
        case ModSpread: return { 0.0, 24.0, 1.0 };
        case ModDurLo:
        case ModDurHi:  return { 0.25, 256.0, 1.0 / 3.0 };
        case ModSmoo:   return { 0.0, 50.0, 1.0 };
        case ModVocFormant: return { -24.0, 24.0, 1.0 };   // demi-tons, comme le potard Formants
        case ModTrkOct: return { -2.0, 2.0, 1.0 };         // octaves, comme le potard Octave du suivi
        default:        return { 0.0, 100.0, 1.0 };  // %, poids, rappel, volume, largeur, clean, désaccord
    }
}

inline double modToNorm (const ModRange& r, double v) noexcept
{
    const double p = clampd ((v - r.lo) / (r.hi - r.lo), 0.0, 1.0);
    return r.skew == 1.0 ? p : std::pow (p, r.skew);
}

inline double modFromNorm (const ModRange& r, double n) noexcept
{
    const double p = r.skew == 1.0 ? n : std::pow (n, 1.0 / r.skew);
    return r.lo + (r.hi - r.lo) * p;
}

struct ModSlot
{
    int target = ModNone;
    double depth = 100.0;   // -100..100 %
    double offset = 50.0;   // 0..100 %
};

struct ModParams
{
    static constexpr int kSlots = 3;
    ModSlot slots[kSlots];
    bool perVoice = false;  // false : un LFO global ; true : une instance par voix (graine + numéro de voix)

    bool any() const noexcept
    {
        for (const auto& s : slots)
            if (s.target != ModNone && s.depth != 0.0) return true;
        return false;
    }
    bool targets (int t) const noexcept
    {
        for (const auto& s : slots)
            if (s.target == t && s.depth != 0.0) return true;
        return false;
    }
};

} // namespace rnd
