#include "GuitarParameters.h"
#include "../plugin/ParamHelpers.h"

using namespace paramhelp;

namespace gparams
{
namespace
{
std::unique_ptr<APF> db (const juce::String& pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.1f), def,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                                      [] (float v, int) { return (v > 0 ? "+" : "") + fmt (v, 1, " dB"); }));
}

std::unique_ptr<APF> hz (const juce::String& pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.0f, 1.0f / 3.0f), def,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                                      [] (float v, int) { return v < 1000 ? fmt (v, 0, " Hz") : fmt (v * 0.001f, 1, " kHz"); }));
}

std::unique_ptr<APF> pctId (const juce::String& pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.1f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (
                                      [] (float v, int) { return fmt (v, 0, " %"); }));
}

std::unique_ptr<APB> boolId (const juce::String& pid, const char* name, bool def)
{
    return std::make_unique<APB> (juce::ParameterID { pid, kVersion }, utf8 (name), def);
}

std::unique_ptr<APC> choiceId (const juce::String& pid, const char* name, juce::StringArray items, int def, bool automatable = true)
{
    return std::make_unique<APC> (juce::ParameterID { pid, kVersion }, utf8 (name), items, def,
                                  juce::AudioParameterChoiceAttributes().withAutomatable (automatable));
}

// déclenchement (commun aux deux modules) : préfixe "d_" ou "g_", libellés préfixés "Dist." / "Gran."
void addClock (juce::AudioProcessorValueTreeState::ParameterLayout& l, const char* pre, const char* label,
               float durLo, float durHi, float durMin, float durMax)
{
    const juce::String L = utf8 (label);
    auto nm = [&] (const char* s) { return L + " " + utf8 (s); };
    l.add (std::make_unique<APC> (juce::ParameterID { p (pre, "mode"), kVersion }, nm ("Déclenchement"),
                                  juce::StringArray { "Libre", "Tempo", "Attaque" }, 0));
    l.add (std::make_unique<APF> (juce::ParameterID { p (pre, "durlo"), kVersion }, nm ("Durée min"), range (durMin, durMax, 0.0f, 1.0f / 3.0f), durLo,
                                  juce::AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (
                                      [] (float v, int) { return v < 1000.0f ? fmt (v, v < 10 ? 1 : 0, " ms") : fmt (v * 0.001f, 2, " s"); })));
    l.add (std::make_unique<APF> (juce::ParameterID { p (pre, "durhi"), kVersion }, nm ("Durée max"), range (durMin, durMax, 0.0f, 1.0f / 3.0f), durHi,
                                  juce::AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (
                                      [] (float v, int) { return v < 1000.0f ? fmt (v, v < 10 ? 1 : 0, " ms") : fmt (v * 0.001f, 2, " s"); })));
    l.add (std::make_unique<APC> (juce::ParameterID { p (pre, "durdist"), kVersion }, nm ("Distribution"), juce::StringArray { "Log", "Expo" }, 0));
    l.add (std::make_unique<APC> (juce::ParameterID { p (pre, "grid"), kVersion }, nm ("Grille"),
                                  juce::StringArray { "1/32", "1/16", "1/8", "1/4", "1/2", utf8 ("1 mes.") }, 1));
    l.add (std::make_unique<APF> (juce::ParameterID { p (pre, "smooth"), kVersion }, nm ("Lissage"), range (0.0f, 500.0f, 0.0f, 0.5f), 10.0f,
                                  juce::AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (
                                      [] (float v, int) { return fmt (v, v < 10 ? 1 : 0, " ms"); })));
    l.add (std::make_unique<API> (juce::ParameterID { p (pre, "seed"), kVersion }, nm ("Graine"), 0, 9999, 1));
    l.add (std::make_unique<APB> (juce::ParameterID { p (pre, "seedlock"), kVersion }, nm ("Graine fixe"), true));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    // ---- global
    l.add (choiceId (id::order, "Ordre", { utf8 ("Distorsion → Granulaire"), utf8 ("Granulaire → Distorsion") }, 0));
    l.add (db (id::outGain, "Sortie", -24, 12, 0));
    l.add (std::make_unique<APF> (juce::ParameterID { id::atkGate, kVersion }, utf8 ("Seuil attaques"), range (-70, -10, 0.1f), -50.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " dB"); })));
    l.add (pctId (id::atkSens, "Sens. attaques", 0, 100, 95));
    l.add (boolId (id::reset, "Reset", false));

    // ---- distorsion aléatoire
    l.add (boolId (p ("d_", "on"), "Dist. On", true));
    addClock (l, "d_", "Dist.", 100.0f, 800.0f, 1.0f, 10000.0f);
    const char* famNames[] = { "Dist. Saturation", "Dist. Écrêtage", "Dist. Repli", "Dist. Asymétrique", "Dist. Redresseur",
                               "Dist. Bits/Fréq.", "Dist. Silence" };
    const float famDef[] = { 100, 60, 40, 60, 30, 20, 0 };
    for (int i = 0; i < 7; ++i)
        l.add (pctId (p ("d_", kFamilyIds[i]), famNames[i], 0, 100, famDef[i]));
    l.add (db (p ("d_", "drivelo"), "Dist. Drive min", -12, 48, 6));
    l.add (db (p ("d_", "drivehi"), "Dist. Drive max", -12, 48, 30));
    l.add (pctId (p ("d_", "bias"), "Dist. Biais", 0, 100, 40));
    l.add (hz (p ("d_", "tonelo"), "Dist. Ton min", 200, 20000, 2000));
    l.add (hz (p ("d_", "tonehi"), "Dist. Ton max", 200, 20000, 12000));
    l.add (boolId (p ("d_", "comp"), "Dist. Compensation", true));
    l.add (choiceId (p ("d_", "os"), "Dist. Qualité", { "Dirty x1", "Clean x2", "Clean x4" }, 2, false));
    l.add (pctId (p ("d_", "mix"), "Dist. Mix", 0, 100, 100));
    l.add (db (p ("d_", "out"), "Dist. Niveau", -24, 12, 0));

    // ---- découpeur granulaire
    l.add (boolId (p ("g_", "on"), "Gran. On", true));
    addClock (l, "g_", "Gran.", 80.0f, 400.0f, 5.0f, 4000.0f);
    l.add (std::make_unique<APF> (juce::ParameterID { p ("g_", "backlo"), kVersion }, utf8 ("Gran. Recul min"), range (0.01f, 8.0f, 0.0f, 0.5f), 0.05f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return fmt (v, v < 1 ? 2 : 1, " s"); })));
    l.add (std::make_unique<APF> (juce::ParameterID { p ("g_", "backhi"), kVersion }, utf8 ("Gran. Recul max"), range (0.01f, 8.0f, 0.0f, 0.5f), 2.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return fmt (v, v < 1 ? 2 : 1, " s"); })));
    l.add (std::make_unique<APF> (juce::ParameterID { p ("g_", "speedlo"), kVersion }, utf8 ("Gran. Vitesse min"), range (-24, 24, 0.01f), -12.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + fmt (v, 1, " dt"); })));
    l.add (std::make_unique<APF> (juce::ParameterID { p ("g_", "speedhi"), kVersion }, utf8 ("Gran. Vitesse max"), range (-24, 24, 0.01f), 12.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + fmt (v, 1, " dt"); })));
    l.add (boolId (p ("g_", "harm"), "Gran. Harm.", true));
    l.add (pctId (p ("g_", "reverse"), "Gran. Envers", 0, 100, 25));
    l.add (choiceId (p ("g_", "env"), "Gran. Enveloppe", { utf8 ("Aléatoire"), "Plate", "Hann", "Percussive", "Inverse" }, 0));
    l.add (db (p ("g_", "gainlo"), "Gran. Gain min", -24, 6, -6));
    l.add (db (p ("g_", "gainhi"), "Gran. Gain max", -24, 6, 0));
    l.add (pctId (p ("g_", "silence"), "Gran. Silence", 0, 100, 0));
    l.add (std::make_unique<API> (juce::ParameterID { p ("g_", "layers"), kVersion }, utf8 ("Gran. Couches"), 1, 4, 1));
    l.add (boolId (p ("g_", "freeze"), "Gran. Gel", false));
    l.add (pctId (p ("g_", "mix"), "Gran. Mix", 0, 100, 60));
    l.add (db (p ("g_", "out"), "Gran. Niveau", -24, 12, 0));

    return l;
}

} // namespace gparams
