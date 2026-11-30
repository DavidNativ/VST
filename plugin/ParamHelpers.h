// Fonctions communes de déclaration des paramètres (RandSynth, RandGuitar).
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace paramhelp
{

inline namespace types {
using APF = juce::AudioParameterFloat;
using APB = juce::AudioParameterBool;
using APC = juce::AudioParameterChoice;
using API = juce::AudioParameterInt;
}

inline constexpr int kVersion = 1;

// Les littéraux du code source sont en UTF-8 : JUCE suppose de l'ASCII pour un const char*, d'où fromUTF8.
inline juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

inline juce::String fmt (float v, int decimals, const char* suffix)
{
    return juce::String (v, decimals) + utf8 (suffix);
}

// Les potards Max avec exponent 3 : valeur = min + (max - min) * position^3  <=>  skew JUCE = 1/3
inline juce::NormalisableRange<float> range (float lo, float hi, float step = 0.0f, float skew = 1.0f)
{
    return { lo, hi, step, skew };
}

inline std::unique_ptr<APF> pct (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.1f), def,
                                  juce::AudioParameterFloatAttributes()
                                      .withLabel ("%")
                                      .withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " %"); }));
}

inline std::unique_ptr<APF> periods (const char* pid, const char* name, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (0.25f, 256.0f, 0.0f, 1.0f / 3.0f), def,
                                  juce::AudioParameterFloatAttributes()
                                      .withLabel (utf8 ("pér."))
                                      .withStringFromValueFunction ([] (float v, int) { return fmt (v, v < 10.0f ? 2 : 1, " pér."); }));
}

inline std::unique_ptr<APF> ms (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.0f, 1.0f / 3.0f), def,
                                  juce::AudioParameterFloatAttributes()
                                      .withLabel ("ms")
                                      .withStringFromValueFunction ([] (float v, int)
                                                                    { return v < 1000.0f ? fmt (v, v < 10.0f ? 1 : 0, " ms") : fmt (v * 0.001f, 2, " s"); }));
}

inline std::unique_ptr<APF> msLong (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.0f, 1.0f / 3.0f), def,
                                  juce::AudioParameterFloatAttributes()
                                      .withLabel ("ms")
                                      .withStringFromValueFunction ([] (float v, int)
                                                                    { return v < 1000.0f ? fmt (v, 0, " ms") : fmt (v * 0.001f, v < 10000.0f ? 2 : 1, " s"); }));
}

inline std::unique_ptr<APF> skewed (const char* pid, const char* name, float lo, float hi, float def, const char* suffix)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.0f, 1.0f / 3.0f), def,
                                  juce::AudioParameterFloatAttributes()
                                      .withStringFromValueFunction ([suffix] (float v, int) { return fmt (v, v < 1.0f ? 3 : (v < 10.0f ? 2 : (v < 100.0f ? 1 : 0)), suffix); }));
}

inline std::unique_ptr<APB> toggle (const char* pid, const char* name, bool def)
{
    return std::make_unique<APB> (juce::ParameterID { pid, kVersion }, utf8 (name), def);
}

inline std::unique_ptr<APC> choice (const char* pid, const char* name, juce::StringArray items, int def, bool automatable = true)
{
    return std::make_unique<APC> (juce::ParameterID { pid, kVersion }, utf8 (name), items, def,
                                  juce::AudioParameterChoiceAttributes().withAutomatable (automatable));
}

} // namespace paramhelp
