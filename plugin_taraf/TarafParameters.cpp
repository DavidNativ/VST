#include "TarafParameters.h"
#include "../plugin/ParamHelpers.h"

using namespace paramhelp;

namespace tparams
{
namespace
{
std::unique_ptr<APF> pctF (const char* pid, const char* name, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (0, 100, 0.1f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " %"); }));
}
std::unique_ptr<APF> db (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.1f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + fmt (v, 1, " dB"); }));
}
std::unique_ptr<APC> cho (const char* pid, const char* name, std::initializer_list<const char*> items, int def)
{
    juce::StringArray a;
    for (auto* i : items) a.add (utf8 (i));
    return std::make_unique<APC> (juce::ParameterID { pid, kVersion }, utf8 (name), a, def);
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<API> (juce::ParameterID { id::strings, kVersion }, utf8 ("Cordes"), 6, 16, 12));
    l.add (cho (id::scale, "Gamme", { "Andalou", "Phrygien", "Majeur", "Mineur", "Pentatonique", "Accord" }, 0));
    l.add (cho (id::root, "Tonique", { "Do", "Do#", "Ré", "Ré#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" }, 4));
    l.add (cho (id::reg, "Registre", { "Grave", "Médium", "Aigu" }, 1));
    l.add (pctF (id::sympathy, "Sympathie", 50));
    l.add (std::make_unique<APF> (juce::ParameterID { id::sustain, kVersion }, utf8 ("Résonance"), range (0.5f, 20.0f, 0.0f, 0.5f), 6.0f,
                                  juce::AudioParameterFloatAttributes().withLabel ("s").withStringFromValueFunction ([] (float v, int) { return fmt (v, 1, " s"); })));
    l.add (pctF (id::bright, "Brillance", 60));
    l.add (std::make_unique<APF> (juce::ParameterID { id::chorus, kVersion }, utf8 ("Chœur"), range (0, 20, 0.1f), 6.0f,
                                  juce::AudioParameterFloatAttributes().withLabel ("c").withStringFromValueFunction ([] (float v, int) { return fmt (v, 1, " c"); })));
    l.add (pctF (id::jawari, "Jawari", 15));
    l.add (pctF (id::drift, "Dérive", 30));
    l.add (std::make_unique<APF> (juce::ParameterID { id::driftSpeed, kVersion }, utf8 ("Dérive Vitesse"), range (0.02f, 2.0f, 0.0f, 0.4f), 0.2f,
                                  juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return fmt (v, 2, " Hz"); })));
    l.add (std::make_unique<APF> (juce::ParameterID { id::rain, kVersion }, utf8 ("Pluie"), range (0.0f, 10.0f, 0.0f, 0.5f), 0.5f,
                                  juce::AudioParameterFloatAttributes().withLabel ("/s").withStringFromValueFunction ([] (float v, int) { return v < 0.01f ? juce::String ("Off") : fmt (v, 1, " /s"); })));
    l.add (db (id::rainLevel, "Pluie Niveau", -36, 0, -12));
    l.add (pctF (id::mix, "Mix", 40));
    l.add (pctF (id::width, "Largeur", 80));
    l.add (db (id::out, "Sortie", -24, 12, 0));
    l.add (std::make_unique<API> (juce::ParameterID { id::seed, kVersion }, utf8 ("Graine"), 0, 9999, 1));
    l.add (std::make_unique<APB> (juce::ParameterID { id::seedlock, kVersion }, utf8 ("Graine fixe"), true));
    l.add (std::make_unique<APB> (juce::ParameterID { id::reset, kVersion }, utf8 ("Reset"), false));
    return l;
}
} // namespace tparams
