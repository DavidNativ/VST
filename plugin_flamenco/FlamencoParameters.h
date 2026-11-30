// Paramètres de RandFlamenco. Identifiants stables (sessions, automations, presets) : ne pas les renommer.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace fparams
{
namespace id
{
    inline constexpr const char* palo = "palo";
    inline constexpr const char* follow = "follow";
    inline constexpr const char* bpm = "bpm";
    inline constexpr const char* sens = "sens";
    inline constexpr const char* wait = "wait";
    inline constexpr const char* uno = "uno";
    inline constexpr const char* seed = "seed";
    inline constexpr const char* seedlock = "seedlock";
    inline constexpr const char* reset = "reset";
    inline constexpr const char* percOn = "perc_on";
    inline constexpr const char* sound = "sound";
    inline constexpr const char* palmeros = "palmeros";
    inline constexpr const char* variation = "variation";
    inline constexpr const char* remate = "remate";
    inline constexpr const char* humano = "humano";
    inline constexpr const char* percLevel = "perc_level";
    inline constexpr const char* jaleo = "jaleo";
    inline constexpr const char* jaleoLevel = "jaleo_level";
    inline constexpr const char* abOn = "ab_on";
    inline constexpr const char* abMode = "ab_mode";
    inline constexpr const char* abAmount = "ab_amount";
    inline constexpr const char* abSpread = "ab_spread";
    inline constexpr const char* abLen = "ab_len";
    inline constexpr const char* abDetune = "ab_detune";
    inline constexpr const char* abWidth = "ab_width";
    inline constexpr const char* abLevel = "ab_level";
    inline constexpr const char* sgOn = "sg_on";
    inline constexpr const char* sgScale = "sg_scale";
    inline constexpr const char* sgRoot = "sg_root";
    inline const char* const sgW[] = { "sg_tercera", "sg_sexta", "sg_octava", "sg_espejo", "sg_eco" };
    inline constexpr const char* sgDelay = "sg_delay";
    inline constexpr const char* sgProb = "sg_prob";
    inline constexpr const char* sgTone = "sg_tone";
    inline constexpr const char* sgLevel = "sg_level";
    inline constexpr const char* dry = "dry";
    inline constexpr const char* out = "out";
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
} // namespace fparams
