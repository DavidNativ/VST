// Paramètres de RandGuitar. Identifiants stables (sessions, automations) : ne pas les renommer.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace gparams
{
namespace id
{
    // global
    inline constexpr const char* order = "order";
    inline constexpr const char* outGain = "out_gain";
    inline constexpr const char* atkGate = "atk_gate";
    inline constexpr const char* atkSens = "atk_sens";
    inline constexpr const char* reset = "reset";
}

// Paramètres d'un module, préfixés "d_" (distorsion) ou "g_" (granulaire)
inline juce::String p (const char* prefix, const char* name) { return juce::String (prefix) + name; }

// noms des familles de courbes, dans l'ordre de rnd::DistFamily
inline const char* const kFamilyIds[] = { "w_soft", "w_hard", "w_fold", "w_asym", "w_rect", "w_crush", "w_sil" };

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

} // namespace gparams
