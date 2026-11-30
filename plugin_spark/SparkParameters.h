// Paramètres de RandSpark. Identifiants stables (sessions, automations, presets) : ne pas les renommer.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace sparams
{
namespace id
{
    // global
    inline constexpr const char* mix = "mix";
    inline constexpr const char* out = "out";
    inline constexpr const char* width = "width";
    inline constexpr const char* seed = "seed";
    inline constexpr const char* seedlock = "seedlock";
    inline constexpr const char* reset = "reset";
    inline constexpr const char* mode = "mode";
    inline constexpr const char* grid = "grid";
    inline constexpr const char* atkGate = "atk_gate";
    // étincelles
    inline constexpr const char* sOn = "s_on";
    inline constexpr const char* sRate = "s_rate";
    inline constexpr const char* sBurst = "s_burst";
    inline constexpr const char* sLenLo = "s_lenlo";
    inline constexpr const char* sLenHi = "s_lenhi";
    inline constexpr const char* sBack = "s_back";
    inline constexpr const char* sReverse = "s_reverse";
    inline constexpr const char* sPitchLo = "s_pitchlo";
    inline constexpr const char* sPitchHi = "s_pitchhi";
    inline constexpr const char* sHarm = "s_harm";
    inline constexpr const char* sStutter = "s_stutter";
    inline constexpr const char* sCrush = "s_crush";
    inline constexpr const char* sDecay = "s_decay";
    inline constexpr const char* sLevel = "s_level";
    // cris
    inline constexpr const char* cOn = "c_on";
    inline constexpr const char* cRate = "c_rate";
    inline constexpr const char* cLenLo = "c_lenlo";
    inline constexpr const char* cLenHi = "c_lenhi";
    inline constexpr const char* cPitchLo = "c_pitchlo";
    inline constexpr const char* cPitchHi = "c_pitchhi";
    inline constexpr const char* cRange = "c_range";
    inline constexpr const char* cRough = "c_rough";
    inline constexpr const char* cSize = "c_size";
    inline constexpr const char* cLevel = "c_level";
    inline const char* const cWeights[] = { "c_wrise", "c_wfall", "c_warch", "c_wtrill", "c_wstep" };
    // voix
    inline constexpr const char* vOn = "v_on";
    inline constexpr const char* vSource = "v_source";
    inline constexpr const char* vRate = "v_rate";
    inline constexpr const char* vBands = "v_bands";
    inline constexpr const char* vFormant = "v_formant";
    inline constexpr const char* vRelease = "v_release";
    inline constexpr const char* vMix = "v_mix";
    inline constexpr const char* vSib = "v_sib";
    // mouvement
    inline constexpr const char* mDepth = "m_depth";
    inline constexpr const char* mSpeed = "m_speed";
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
} // namespace sparams
