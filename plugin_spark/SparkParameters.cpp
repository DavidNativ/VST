#include "SparkParameters.h"
#include "../plugin/ParamHelpers.h"

using namespace paramhelp;

namespace sparams
{
namespace
{
std::unique_ptr<APF> db (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.1f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
                                      [] (float v, int) { return (v > 0 ? "+" : "") + fmt (v, 1, " dB"); }));
}
std::unique_ptr<APF> msF (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.0f, 0.4f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (
                                      [] (float v, int) { return v < 1000.0f ? fmt (v, v < 10 ? 1 : 0, " ms") : fmt (v * 0.001f, 2, " s"); }));
}
std::unique_ptr<APF> hzF (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.0f, 0.35f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (
                                      [] (float v, int) { return v < 1.0f ? fmt (v, 2, " Hz") : v < 1000.0f ? fmt (v, v < 10 ? 1 : 0, " Hz") : fmt (v * 0.001f, 2, " kHz"); }));
}
std::unique_ptr<APF> st (const char* pid, const char* name, float lo, float hi, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (lo, hi, 0.01f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("dt").withStringFromValueFunction (
                                      [] (float v, int) { return (v > 0.005f ? "+" : "") + fmt (v, 1, " dt"); }));
}
std::unique_ptr<APF> pctF (const char* pid, const char* name, float def)
{
    return std::make_unique<APF> (juce::ParameterID { pid, kVersion }, utf8 (name), range (0, 100, 0.1f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (
                                      [] (float v, int) { return fmt (v, 0, " %"); }));
}
std::unique_ptr<APB> tog (const char* pid, const char* name, bool def) { return std::make_unique<APB> (juce::ParameterID { pid, kVersion }, utf8 (name), def); }
std::unique_ptr<APC> cho (const char* pid, const char* name, juce::StringArray items, int def)
{
    return std::make_unique<APC> (juce::ParameterID { pid, kVersion }, utf8 (name), items, def);
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    // global
    l.add (pctF (id::mix, "Mix", 70));
    l.add (db (id::out, "Sortie", -24, 12, 0));
    l.add (pctF (id::width, "Largeur", 70));
    l.add (std::make_unique<API> (juce::ParameterID { id::seed, kVersion }, utf8 ("Graine"), 0, 9999, 1));
    l.add (tog (id::seedlock, "Graine fixe", true));
    l.add (tog (id::reset, "Reset", false));
    l.add (cho (id::mode, "Déclenchement", { "Libre", "Tempo", "Attaque" }, 0));
    l.add (cho (id::grid, "Grille", { "1/32", "1/16", "1/8", "1/4", "1/2", utf8 ("1 mes.") }, 1));
    l.add (std::make_unique<APF> (juce::ParameterID { id::atkGate, kVersion }, utf8 ("Seuil attaques"), range (-70, -10, 0.1f), -50.0f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " dB"); })));
    // étincelles
    l.add (tog (id::sOn, "Étincelles", true));
    l.add (hzF (id::sRate, "Ét. Densité", 0.1f, 40.0f, 4.0f));
    l.add (pctF (id::sBurst, "Ét. Rafale", 40));
    l.add (msF (id::sLenLo, "Ét. Longueur min", 2, 500, 8));
    l.add (msF (id::sLenHi, "Ét. Longueur max", 2, 500, 90));
    l.add (std::make_unique<APF> (juce::ParameterID { id::sBack, kVersion }, utf8 ("Ét. Profondeur"), range (0.05f, 4.0f, 0.0f, 0.5f), 1.5f,
                                  juce::AudioParameterFloatAttributes().withLabel ("s").withStringFromValueFunction ([] (float v, int) { return v < 1.0f ? fmt (v * 1000.0f, 0, " ms") : fmt (v, 2, " s"); })));
    l.add (pctF (id::sReverse, "Ét. Envers", 70));
    l.add (st (id::sPitchLo, "Ét. Hauteur min", -24, 24, -12));
    l.add (st (id::sPitchHi, "Ét. Hauteur max", -24, 24, 12));
    l.add (tog (id::sHarm, "Ét. Harmoniques", true));
    l.add (std::make_unique<API> (juce::ParameterID { id::sStutter, kVersion }, utf8 ("Ét. Bégaiement"), 1, 16, 6));
    l.add (pctF (id::sCrush, "Ét. Craquement", 25));
    l.add (pctF (id::sDecay, "Ét. Éclat", 60));
    l.add (db (id::sLevel, "Ét. Niveau", -24, 12, 0));
    // cris
    l.add (tog (id::cOn, "Cris", true));
    l.add (hzF (id::cRate, "Cris Fréquence", 0.05f, 10.0f, 0.8f));
    l.add (msF (id::cLenLo, "Cris Durée min", 20, 800, 60));
    l.add (msF (id::cLenHi, "Cris Durée max", 20, 800, 260));
    l.add (hzF (id::cPitchLo, "Cris Hauteur min", 100, 3000, 400));
    l.add (hzF (id::cPitchHi, "Cris Hauteur max", 100, 3000, 1400));
    l.add (std::make_unique<APF> (juce::ParameterID { id::cRange, kVersion }, utf8 ("Cris Étendue"), range (0, 24, 0.01f), 9.0f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dt").withStringFromValueFunction ([] (float v, int) { return fmt (v, 1, " dt"); })));
    const char* wn[] = { "Cris Montée", "Cris Descente", "Cris Arche", "Cris Trille", "Cris Marches" };
    const float wd[] = { 60, 50, 70, 40, 30 };
    for (int i = 0; i < 5; ++i)
        l.add (pctF (id::cWeights[i], wn[i], wd[i]));
    l.add (pctF (id::cRough, "Cris Raucité", 25));
    l.add (std::make_unique<APF> (juce::ParameterID { id::cSize, kVersion }, utf8 ("Cris Taille"), range (50, 200, 0.1f), 130.0f,
                                  juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return fmt (v, 0, " %"); })));
    l.add (db (id::cLevel, "Cris Niveau", -24, 12, -6));
    // voix
    l.add (tog (id::vOn, "Voix", true));
    l.add (cho (id::vSource, "Voix Source", { "Babil", utf8 ("Entrée"), "Voyelles", "Bruit" }, 0));
    l.add (hzF (id::vRate, "Voix Débit", 0.5f, 14.0f, 5.0f));
    l.add (cho (id::vBands, "Voix Bandes", { "8", "16", "24", "32" }, 2));
    l.add (st (id::vFormant, "Voix Formants", -12, 12, 0));
    l.add (msF (id::vRelease, "Voix Release", 5, 400, 40));
    l.add (pctF (id::vMix, "Voix Mix", 80));
    l.add (pctF (id::vSib, "Voix Sibilances", 20));
    // mouvement
    l.add (pctF (id::mDepth, "Dérive", 30));
    l.add (hzF (id::mSpeed, "Dérive Vitesse", 0.02f, 5.0f, 0.3f));
    return l;
}
} // namespace sparams
