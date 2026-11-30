// Paramètres de RandTaraf. Identifiants stables (sessions, automations, presets) : ne pas les renommer.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace tparams
{
namespace id
{
    inline constexpr const char* strings = "strings";
    inline constexpr const char* scale = "scale";
    inline constexpr const char* root = "root";
    inline constexpr const char* reg = "register";
    inline constexpr const char* sympathy = "sympathy";
    inline constexpr const char* sustain = "sustain";
    inline constexpr const char* bright = "bright";
    inline constexpr const char* chorus = "chorus";
    inline constexpr const char* jawari = "jawari";
    inline constexpr const char* drift = "drift";
    inline constexpr const char* driftSpeed = "drift_speed";
    inline constexpr const char* rain = "rain";
    inline constexpr const char* rainLevel = "rain_level";
    inline constexpr const char* mix = "mix";
    inline constexpr const char* width = "width";
    inline constexpr const char* out = "out";
    inline constexpr const char* seed = "seed";
    inline constexpr const char* seedlock = "seedlock";
    inline constexpr const char* reset = "reset";
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
} // namespace tparams
